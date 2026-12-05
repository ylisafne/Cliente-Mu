# Cliente-Mu — Cliente MU Online para navegador (WebAssembly)

Port web propio del cliente C++ **MuMain** (Season 6 Ep.3) compilado a WebAssembly con Emscripten,
conectado a un servidor **OpenMU** a través de un gateway WebSocket → TCP.

Responde y documenta en **español**.

## Alcance actual

**Objetivo único: un cliente funcional en el navegador** — arranca, renderiza, suena, conecta a
OpenMU, permite login, selección de personaje y jugar.

**Fuera de alcance por ahora** (no implementar, no dejar stubs, ignorar en las referencias):
Meta Pixel, Google Tag Manager, Sentry u otra analítica/monitoreo, pagos/recargas (Stripe),
WebRTC (`/mu-rtc`), controles táctiles / modo móvil, landing o selector visual de servidores,
deploy de producción (Docker, Traefik, TLS, dominios).

## Origen del código

- Cliente base: fork de https://github.com/Mutizens/MuMain (antes `sven-n/MuMain`).
  - Ya usa **SDL3 + SDL_GPU**, CMake 3.25+ con `CMakePresets.json`, vcpkg y builds Windows/Linux/macOS.
  - El namespace `SEASON3B::` (UI), `PacketFunctions_ClientToServer` y `Connection` vienen de ahí.
- Servidor: https://github.com/MUnique/OpenMU (C# / .NET + PostgreSQL), corriendo en local.
  Docs de paquetes: https://munique.github.io/OpenMU/Packets
- Referencia principal: build de **MuWebV2** (proyecto en el que participé; su repo fue público y luego
  pasó a privado) en `Example/`:
  - `html.html` — página del cliente: canvas, loader, recuperación de arranque, conexión a `/mu-tcp`.
  - `Js export.js` — glue JS de Emscripten (`Main.js`): flags de compilación, carga de `Main.data`,
    imports que espera el WASM.
  - `Main.wasm` — binario del cliente: rutas de fuentes, nombres de clases/funciones (símbolos
    demangled), librerías y versiones usadas.

## Reglas

- **Usar `Example/` como referencia de primera fuente** para reconstruir lo que ya estaba
  avanzado en MuWebV2: comportamiento del loader, protocolo del gateway, estructura de clases
  (`MuRendererDiligent`, `MiniAudioBackend`, `CUIRenderTextSDLTtf`, `Connection`, `MuLogger`, ...),
  flags de Emscripten y orden de inicialización. Ante la duda sobre "cómo lo hacía MuWebV2",
  consultar estos archivos antes de inventar una solución.
  - `html.html` y `Js export.js` son legibles: reutilizar y adaptar **solo lo que necesita el cliente**
    (canvas, carga de `Main.js`/`Main.data`, reintentos de arranque, URL del gateway). Descartar
    Pixel, GTM, Sentry, pagos, WebRTC, móvil y landing.
  - `Main.wasm`: extraer información con `strings` / `wasm-objdump` / `wasm2wat` para guiar la
    reimplementación en C++ sobre MuMain upstream (no hay fuentes C++ que recuperar del binario).
- No reutilizar dominios, claves ni endpoints del proyecto anterior (`MUPRUEBA.com`, etc.).
- Los assets (`Data/`) y el código base de MuMain derivan de Webzen: no subirlos a repos públicos.
- Mantener el cliente **compilable también en desktop** (Windows) mientras sea posible: el código web
  va detrás de `#ifdef __EMSCRIPTEN__` o en backends separados, no rompe el path nativo.
- Cambios mínimos sobre upstream para poder hacer merge de Mutizens/MuMain con frecuencia.
- No commitear secretos (`.env`, credenciales de DB).

## Decisiones tomadas

- **Base = MuMain upstream actual** (no el commit antiguo de MuWebV2). Upstream ya renderiza con
  **SDL_GPU**, la UI es **RmlUi** y tiene costuras para ports: `cmake/targets/<target>.cmake`
  (el target `web` se elige solo con `CMAKE_SYSTEM_NAME=Emscripten`), adapters en `*/Adapters/`,
  contenido vía `Core/Content`, y la red vía `MU_TARGET_SYMBOL_ADAPTER`. **El port se hace por esas
  costuras**, sin tocar CMake compartido (ver `client/docs/build/README.md`, sección Targets).
- **Render = SDL_GPU con backend WebGPU** (no Diligent). SDL 3.4.8 (submódulo) solo trae
  d3d12/metal/vulkan: hay que añadir un backend WebGPU a SDL_GPU (partir del PR comunitario).
  Upstream ya valida que todos los shaders convierten a WGSL (`scripts/check_shaders_wgsl.py`).
- MuWebV2 se basó en un MuMain anterior (sin RmlUi, con Diligent/GL): su código es referencia de
  comportamiento (loader, gateway, red, audio), no de render ni de UI.
- Seguir `client/AGENTS.md` y `client/docs/CODING_RULES.md` en todo cambio dentro de `client/`.

## Entorno

- Proyecto en `C:\dev\Cliente-Mu` (fuera de OneDrive a propósito: repos y builds pesan GB).
- Herramientas en `C:\dev\tools`: `emsdk\` (Emscripten latest) y `buildenv\` (venv con CMake y Ninja).

## Stack

| Capa | Tecnología |
|---|---|
| Lenguaje / toolchain | C++20, **Emscripten** (emsdk), CMake preset `wasm` |
| Ventana / input | **SDL3** (build Emscripten), teclado y ratón |
| Render | **SDL_GPU → WebGPU** (backend nuevo en SDL), shaders SPIR-V → WGSL; UI con RmlUi sobre SDL_GPU |
| Audio | **miniaudio** (+ dr_mp3/dr_wav) y **stb_vorbis** |
| Texto | **SDL_ttf + HarfBuzz** |
| Logs | **spdlog** |
| Red (cliente) | `Connection` reimplementado en C++ con `<emscripten/websocket.h>` (sustituye la ClientLibrary .NET Native AOT, que no corre en WASM). Se mantienen `PacketFunctions_*` y el cifrado (XOR32 / SimpleModulus) |
| Gateway | Proxy mínimo WebSocket → TCP en `/mu-tcp`, local en `:8787`, OpenMU en `127.0.0.1:44405` |
| Assets | `Main.data` vía `file_packager`, persistencia de config con IDBFS |
| Página | `index.html` mínimo + JS vanilla: canvas, loader con progreso y reintentos |

## Estructura prevista

```
Cliente-Mu/
├─ client/            # MuMain + port web (submódulo → rama client-web)
├─ Example/           # build de referencia de MuWebV2
├─ env.sh             # entorno de build (emsdk, CMake, Ninja)
├─ web/               # index.html y JS del loader
├─ gateway/           # proxy WebSocket → TCP
└─ CLAUDE.md
```

## Hoja de ruta

0. **Build Emscripten**: `cmake/targets/web.cmake` + preset `wasm`, compila y enlaza; el cliente
   arranca en el navegador (sin GPU todavía: debe fallar limpio al crear el dispositivo).
1. **Render**: backend WebGPU para SDL_GPU; shaders WGSL; RmlUi encima.
2. **Assets y audio**: empaquetado de `Data/` en `Main.data`, miniaudio, SDL_ttf.
3. **Red**: `Connection` sobre WebSocket + gateway `/mu-tcp`; login contra OpenMU local.
4. **Jugable**: selección de personaje, entrar al mapa, moverse, combatir, inventario, chat.

## Repositorio

Repo privado https://github.com/ylisafne/Cliente-Mu con dos ramas:

- `main` — raíz del proyecto (este `CLAUDE.md`, `env.sh`, `Example/`) y `client/` como submódulo.
- `client-web` — el cliente: instantánea de Mutizens/MuMain en `f2ccba9ca` (sin historial) + el port
  web. `client/` apunta a esta rama del mismo repo. Los commits del cliente se hacen dentro de
  `client/` y se suben a `client-web`; luego se actualiza el puntero del submódulo en `main`.

Upstream: para traer cambios de Mutizens/MuMain, añadir el remoto `upstream` en `client/` y aplicar
los cambios nuevos (no hay historial común: usar `git diff f2ccba9ca..upstream/main | git apply -3`
o `git merge --allow-unrelated-histories`).

## Comandos

```bash
# Clonar en otro equipo (Git Bash)
git clone -b main --recurse-submodules https://github.com/ylisafne/Cliente-Mu.git C:/dev/Cliente-Mu
# Herramientas (una vez): emsdk en C:/dev/tools/emsdk, CMake y Ninja en el venv C:/dev/tools/buildenv
git clone --depth 1 https://github.com/emscripten-core/emsdk.git C:/dev/tools/emsdk
C:/dev/tools/emsdk/emsdk.bat install latest && C:/dev/tools/emsdk/emsdk.bat activate latest
python -m venv C:/dev/tools/buildenv && C:/dev/tools/buildenv/Scripts/python -m pip install cmake ninja
# Requisito extra: .NET SDK (el configure restaura el paquete de paquetes de OpenMU)

# Cada sesión
source /c/dev/Cliente-Mu/env.sh
cd /c/dev/Cliente-Mu/client
cmake --preset wasm                    # configurar
cmake --build --preset wasm-release    # compilar (salida en client/out/build/wasm)
```

- En el equipo original Windows bloquea `SDL_syslocale.c.o` al compilar (falso positivo del antivirus):
  excluir `client/out` del antivirus o compilar en otro equipo.

## Notas técnicas

- WebAssembly no puede abrir sockets TCP: toda la red pasa por el gateway WebSocket.
- Evitar pthreads salvo que se configuren cabeceras COOP/COEP (SharedArrayBuffer).
- El bucle principal debe usar `emscripten_set_main_loop` (no bucles bloqueantes).
- Rutas de archivos: case-sensitive en el FS virtual de Emscripten (los assets de MU mezclan mayúsculas).
- Overrides de servidor por URL (`?tcp=`, `?serverip=`) solo en origen local.
