#!/usr/bin/env python3
"""WebSocket-to-TCP relay for the browser client (Python 3.9+, standard library only).

The web client opens no TCP socket: each of its connections is a WebSocket to /relay/{host}/{port}, and this relay
opens that TCP connection and carries its bytes both ways as binary messages (the protocol
ClientLibrary/DeferredTcpPipe.cs speaks on desktop). It serves plain ws:// on a local port; a web server in front
(nginx) gives it TLS.

Only the servers allowed are reached, so it is no open proxy: --hosts names the hosts the client may ask for and
--ports the ports. Every allowed host is taken to be this machine and connected at --target (127.0.0.1).

    python3 mu_ws_relay.py --listen 127.0.0.1:8090 \
        --hosts localhost,127.0.0.1,184.174.36.130 --ports 44405,44406,45901-45906,45980
"""

from __future__ import annotations

import argparse
import asyncio
import base64
import hashlib
import logging
import struct
import urllib.parse

GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
MAX_MESSAGE = 1 << 20
OPCODE_CONTINUATION, OPCODE_TEXT, OPCODE_BINARY = 0x0, 0x1, 0x2
OPCODE_CLOSE, OPCODE_PING, OPCODE_PONG = 0x8, 0x9, 0xA

log = logging.getLogger("mu-relay")


def parse_ports(text: str) -> set[int]:
    ports = set()
    for part in text.split(","):
        part = part.strip()
        if "-" in part:
            low, high = part.split("-")
            ports.update(range(int(low), int(high) + 1))
        elif part:
            ports.add(int(part))
    return ports


def frame(opcode: int, payload: bytes = b"") -> bytes:
    header = bytes([0x80 | opcode])
    length = len(payload)
    if length < 126:
        header += bytes([length])
    elif length < 1 << 16:
        header += bytes([126]) + struct.pack(">H", length)
    else:
        header += bytes([127]) + struct.pack(">Q", length)
    return header + payload


async def read_frame(reader: asyncio.StreamReader) -> tuple[bool, int, bytes]:
    first, second = await reader.readexactly(2)
    fin, opcode = bool(first & 0x80), first & 0x0F
    masked, length = bool(second & 0x80), second & 0x7F
    if length == 126:
        (length,) = struct.unpack(">H", await reader.readexactly(2))
    elif length == 127:
        (length,) = struct.unpack(">Q", await reader.readexactly(8))
    if length > MAX_MESSAGE:
        raise ValueError(f"frame of {length} bytes")
    if not masked:
        raise ValueError("unmasked client frame")
    mask = await reader.readexactly(4)
    data = bytearray(await reader.readexactly(length))
    for i in range(length):
        data[i] ^= mask[i & 3]
    return fin, opcode, bytes(data)


class Relay:
    def __init__(self, hosts: set[str], ports: set[int], target: str):
        self.hosts = {h.lower() for h in hosts}
        self.ports = ports
        self.target = target

    async def handle(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        peer = writer.get_extra_info("peername")
        try:
            request = await asyncio.wait_for(reader.readuntil(b"\r\n\r\n"), 10)
        except (asyncio.IncompleteReadError, asyncio.LimitOverrunError, asyncio.TimeoutError):
            writer.close()
            return
        lines = request.decode("latin-1").split("\r\n")
        method, path, _ = (lines[0].split(" ") + ["", "", ""])[:3]
        headers = {}
        for line in lines[1:]:
            if ":" in line:
                name, value = line.split(":", 1)
                headers[name.strip().lower()] = value.strip()
        client = headers.get("x-real-ip", peer[0] if peer else "?")

        target = self.parse_target(path)
        key = headers.get("sec-websocket-key")
        if method != "GET" or "websocket" not in headers.get("upgrade", "").lower() or not key:
            await self.refuse(writer, "400 Bad Request")
            return
        if target is None:
            log.warning("%s: refused %s", client, path)
            await self.refuse(writer, "403 Forbidden")
            return
        host, port = target
        try:
            server_reader, server_writer = await asyncio.wait_for(asyncio.open_connection(self.target, port), 10)
        except (OSError, asyncio.TimeoutError) as error:
            log.warning("%s: %s:%d unreachable: %s", client, host, port, error)
            await self.refuse(writer, "502 Bad Gateway")
            return

        accept = base64.b64encode(hashlib.sha1((key + GUID).encode()).digest()).decode()
        writer.write(("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                      f"Sec-WebSocket-Accept: {accept}\r\n\r\n").encode())
        await writer.drain()
        log.info("%s: open to %s:%d", client, host, port)

        upstream = asyncio.ensure_future(self.client_to_server(reader, writer, server_writer))
        downstream = asyncio.ensure_future(self.server_to_client(server_reader, writer))
        done, pending = await asyncio.wait({upstream, downstream}, return_when=asyncio.FIRST_COMPLETED)
        for task in pending:
            task.cancel()
        for task in done:
            # A side that closes ends its copy with an error (a short read, a reset): that is the end, not a fault.
            if not task.cancelled() and task.exception() is not None:
                log.debug("%s: %s:%d ended: %r", client, host, port, task.exception())
        for stream in (server_writer, writer):
            try:
                stream.close()
            except OSError:
                pass
        log.info("%s: closed %s:%d", client, host, port)

    def parse_target(self, path: str) -> tuple[str, int] | None:
        parts = [urllib.parse.unquote(p) for p in urllib.parse.urlsplit(path).path.split("/") if p]
        if len(parts) < 2 or not parts[-1].isdigit():
            return None
        host, port = parts[-2].lower(), int(parts[-1])
        if host not in self.hosts or port not in self.ports:
            return None
        return host, port

    @staticmethod
    async def refuse(writer: asyncio.StreamWriter, status: str) -> None:
        writer.write(f"HTTP/1.1 {status}\r\nContent-Length: 0\r\nConnection: close\r\n\r\n".encode())
        try:
            await writer.drain()
        finally:
            writer.close()

    @staticmethod
    async def client_to_server(reader, writer, server_writer) -> None:
        while True:
            fin, opcode, data = await read_frame(reader)
            if opcode in (OPCODE_BINARY, OPCODE_CONTINUATION, OPCODE_TEXT):
                server_writer.write(data)
                await server_writer.drain()
            elif opcode == OPCODE_PING:
                writer.write(frame(OPCODE_PONG, data))
                await writer.drain()
            elif opcode == OPCODE_CLOSE:
                writer.write(frame(OPCODE_CLOSE, data[:2]))
                await writer.drain()
                return

    @staticmethod
    async def server_to_client(server_reader, writer) -> None:
        while True:
            data = await server_reader.read(65536)
            if not data:
                writer.write(frame(OPCODE_CLOSE, struct.pack(">H", 1000)))
                await writer.drain()
                return
            writer.write(frame(OPCODE_BINARY, data))
            await writer.drain()


async def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--listen", default="127.0.0.1:8090")
    parser.add_argument("--hosts", required=True, help="comma-separated hosts the client may ask for")
    parser.add_argument("--ports", required=True, help="comma-separated ports and ranges, e.g. 44405,45901-45906")
    parser.add_argument("--target", default="127.0.0.1", help="where every allowed host is connected")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")

    relay = Relay({h.strip() for h in args.hosts.split(",") if h.strip()}, parse_ports(args.ports), args.target)
    address, port = args.listen.rsplit(":", 1)
    server = await asyncio.start_server(relay.handle, address, int(port))
    log.info("listening on %s; hosts %s; ports %s", args.listen, sorted(relay.hosts), sorted(relay.ports))
    async with server:
        await server.serve_forever()


if __name__ == "__main__":
    asyncio.run(main())
