// The web shop of the page: a window over the game with the catalog of the Web shop plugin of Muinca-OpenMU
// (/api/shop), by categories, which sells items for the coins of the account and delivers them straight into the
// inventory of the character in the game. index.html loads it with the build's version.
//
// The shop logs in with the account the page keeps (muWebSession, the one the player logged in with on the page's
// form), or asks for it once when the page has none; the plugin answers with a token, which is kept in this tab's
// sessionStorage. Each purchase carries an id, kept until an answer comes: a purchase whose answer was lost is sent
// again with the same id, and the plugin answers it again instead of selling twice.
(() => {
  "use strict";

  const kApi = "/api/shop";
  const kTokenKey = "muShopToken";
  const kMainScene = 5;
  const kScenePollMs = 500;
  const kClassNames = { dk: "Dark Knight", dw: "Dark Wizard", elf: "Fairy Elf", mg: "Magic Gladiator", dl: "Dark Lord", sum: "Summoner", rf: "Rage Fighter" };
  const kErrors = {
    invalid_credentials: "Usuario o contraseña incorrectos.",
    account_banned: "La cuenta está bloqueada.",
    account_locked: "La cuenta está bloqueada un rato por contraseñas incorrectas.",
    too_many_attempts: "Demasiados intentos. Prueba más tarde.",
    login_disabled: "El inicio de sesión de la tienda está cerrado.",
    shop_disabled: "La tienda está cerrada.",
    invalid_session: "Tu sesión de la tienda terminó. Vuelve a abrirla.",
    unknown_product: "Este producto ya no está a la venta.",
    not_online: "Entra al juego con un personaje para recibir los objetos.",
    busy: "Tu personaje no puede recibir objetos ahora (comercio, NPC o cambio de mapa). Inténtalo en un momento.",
    inventory_full: "No hay sitio en el inventario. Haz espacio y vuelve a intentarlo; no se cobró nada.",
    not_enough_coins: "No tienes suficientes monedas.",
    save_failed: "No se pudo guardar la compra; no se cobró nada. Inténtalo de nuevo.",
    invalid_request: "La compra no es válida. Recarga la tienda.",
  };

  const css = `
#mu-shop-button {
  position: fixed; z-index: 30; top: 8px; right: 8px; display: none; padding: 7px 14px 7px 12px;
  border: 1px solid #c9a55a; border-radius: 4px; background: linear-gradient(#3a2c17, #1d150a); color: #ffe0a0;
  font: bold 13px Georgia, serif; letter-spacing: .06em; cursor: pointer; box-shadow: 0 2px 10px #000a;
}
#mu-shop-button:hover { filter: brightness(1.15); }
body.mu-shop-available #mu-shop-button { display: block; }
body.mu-shop-open #mu-shop-button, body.mu-login-open #mu-shop-button { display: none; }
body.mu-mobile #mu-shop-button { top: auto; bottom: calc(env(safe-area-inset-bottom) + 8px); right: auto; left: 50%; transform: translateX(-50%); }
#mu-shop { position: fixed; inset: 0; z-index: 45; display: none; place-items: center; padding: 16px; background: #000c;
  -webkit-user-select: text; user-select: text; }
#mu-shop, #mu-shop * { box-sizing: border-box; }
#mu-shop [hidden] { display: none !important; }
body.mu-shop-open #mu-shop { display: grid; }
#mu-shop button { font: inherit; color: inherit; }
#mu-shop .shop-panel { position: relative; display: flex; flex-direction: column; width: min(1120px, 100%); height: min(720px, 100%);
  border: 1px solid #8a6c3a; border-radius: 6px; background: #0c0a07; color: #e8d6a8; font: 13px/1.4 Arial, sans-serif;
  box-shadow: 0 0 0 1px #000, 0 24px 70px #000; overflow: hidden; outline: none; }
#mu-shop header { flex: none; display: flex; gap: 16px; align-items: center; padding: 12px 14px 12px 20px; border-bottom: 1px solid #3d301b;
  background: linear-gradient(#22190d, #120d07); }
#mu-shop h2 { margin: 0; color: #f2cf7a; font: bold 22px Georgia, serif; letter-spacing: .05em; text-shadow: 1px 2px #000; }
#mu-shop .shop-who { flex: 1; min-width: 0; color: #a99e8d; font-size: 12px; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
#mu-shop .shop-who strong { color: #e8d6a8; }
#mu-shop .shop-balance { margin-left: auto; padding: 5px 12px; border: 1px solid #5d4a2a; border-radius: 3px; background: #090806; text-align: right; white-space: nowrap; }
#mu-shop .shop-balance span { display: block; color: #8c806b; font-size: 10px; letter-spacing: .08em; text-transform: uppercase; }
#mu-shop .shop-balance strong { color: #f2d177; font: bold 17px Georgia, serif; }
#mu-shop .shop-close { flex: none; width: 34px; height: 34px; border: 1px solid #6f5527; border-radius: 4px; background: #1d150a; font: 20px/1 Georgia, serif; cursor: pointer; }
#mu-shop .shop-close:hover { border-color: #c9a55a; }
#mu-shop .shop-main { flex: 1; min-height: 0; display: grid; grid-template-columns: 200px minmax(0, 1fr) 300px; }
#mu-shop .shop-nav { display: flex; flex-direction: column; gap: 8px; min-height: 0; min-width: 0; padding: 12px; border-right: 1px solid #2c2214; background: #100c07; }
#mu-shop .shop-nav input, #mu-shop .shop-nav select, #mu-shop .shop-login input { width: 100%; min-width: 0; padding: 7px 9px; border: 1px solid #5d4a2a;
  border-radius: 3px; background: #070605; color: #ead7a5; font: 13px Arial, sans-serif; }
#mu-shop .shop-tabs { flex: 1; min-height: 0; display: flex; flex-direction: column; gap: 2px; overflow: auto; margin-top: 4px; scrollbar-width: thin; }
#mu-shop .shop-tab { display: flex; justify-content: space-between; gap: 6px; padding: 8px 10px; border: 1px solid transparent; border-radius: 3px;
  background: none; color: #b9a988; text-align: left; cursor: pointer; }
#mu-shop .shop-tab:hover { background: #1c150c; color: #e8d6a8; }
#mu-shop .shop-tab[aria-selected="true"] { border-color: #8a6c3a; background: linear-gradient(90deg, #3a2c14, #1c150c); color: #ffe6ad; font-weight: bold; }
#mu-shop .shop-tab small { color: #7d715e; font-weight: normal; }
#mu-shop .shop-body { min-height: 0; overflow: auto; padding: 12px; scrollbar-color: #76613e #111; }
#mu-shop .shop-heading { display: flex; justify-content: space-between; align-items: baseline; margin: 0 2px 10px; }
#mu-shop .shop-heading h3 { margin: 0; color: #f2cf7a; font: bold 16px Georgia, serif; }
#mu-shop .shop-count { color: #7d715e; font-size: 12px; }
#mu-shop .shop-grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(140px, 1fr)); gap: 10px; }
#mu-shop .shop-tile { position: relative; display: flex; flex-direction: column; gap: 6px; padding: 8px; border: 1px solid #33281a; border-radius: 4px;
  background: #15100a; text-align: center; cursor: pointer; transition: border-color .12s, background .12s; }
#mu-shop .shop-tile:hover { border-color: #8a6c3a; background: #1c150c; }
#mu-shop .shop-tile[aria-pressed="true"] { border-color: #e2c27a; background: #241b0e; box-shadow: 0 0 12px #e2c27a33; }
#mu-shop .shop-slot { position: relative; display: grid; place-items: center; height: 120px; border: 1px solid #2a2116; border-radius: 3px; overflow: hidden;
  background: radial-gradient(circle at 50% 45%, #2a2014, #080605 75%); }
#mu-shop .shop-slot { padding: 4px; }
#mu-shop .shop-slot img { width: 100%; height: 100%; min-height: 0; object-fit: contain; filter: drop-shadow(0 2px 4px #000); }
#mu-shop .shop-slot.mosaic { grid-template-columns: repeat(var(--cols), minmax(0, 1fr)); grid-auto-rows: minmax(0, 1fr); gap: 0; padding: 2px; }
#mu-shop .shop-slot.mosaic > div { width: 100%; height: 100%; min-height: 0; overflow: hidden; }
#mu-shop .shop-slot.mosaic .shop-glyph { font-size: 20px; }
#mu-shop .shop-glyph { color: #6d5833; font: bold 34px Georgia, serif; }
#mu-shop .shop-pieces { position: absolute; right: 4px; bottom: 4px; padding: 0 6px; border-radius: 8px; background: #000b; color: #d9c79d; font-size: 10px; }
#mu-shop .shop-tile-name { min-height: 2.5em; font: bold 12px/1.25 Arial, sans-serif; color: #f4ecd8; }
#mu-shop .shop-tile-price { color: #f2d177; font: bold 14px Georgia, serif; }
#mu-shop .shop-tile-price small { color: #8c806b; font: 10px Arial, sans-serif; }
#mu-shop .name-exc { color: #5cff5c !important; }
#mu-shop .name-anc { color: #33e8c4 !important; }
#mu-shop .name-high { color: #ffcc4d !important; }
#mu-shop .shop-detail { display: flex; flex-direction: column; min-height: 0; border-left: 1px solid #2c2214; background: #0f0b07; }
#mu-shop .shop-detail-scroll { flex: 1; min-height: 0; overflow: auto; padding: 14px; scrollbar-width: thin; }
#mu-shop .shop-detail-close { display: none; }
#mu-shop .shop-detail .shop-slot { height: 170px; margin-bottom: 12px; }
#mu-shop .shop-tooltip { padding: 12px 10px; border: 1px solid #3a3a46; border-radius: 3px; background: #05050acc; text-align: center; font-size: 12px; line-height: 1.55; }
#mu-shop .shop-tooltip .t-name { font: bold 14px Arial, sans-serif; color: #f4ecd8; margin-bottom: 4px; }
#mu-shop .shop-tooltip .t-line { color: #d8d8d8; }
#mu-shop .shop-tooltip .t-blue { color: #8cb0ff; }
#mu-shop .shop-tooltip .t-exc { color: #8cb0ff; }
#mu-shop .shop-tooltip .t-extra { color: #d79cff; }
#mu-shop .shop-tooltip .t-anc { color: #ffd84f; }
#mu-shop .shop-tooltip .t-gap { height: 8px; }
#mu-shop .shop-tooltip .t-class { color: #9a9a9a; font-size: 11px; }
#mu-shop .shop-piece { display: grid; grid-template-columns: 34px 1fr; gap: 8px; align-items: center; margin: 4px 0; padding: 4px; border-radius: 3px; text-align: left; }
#mu-shop .shop-piece img { width: 34px; height: 34px; object-fit: contain; }
#mu-shop .shop-desc { margin: 10px 0 0; color: #a99e8d; font-size: 12px; }
#mu-shop .shop-buybar { flex: none; display: flex; align-items: center; justify-content: space-between; gap: 10px; padding: 12px 14px; border-top: 1px solid #2c2214; background: #15100a; }
#mu-shop .shop-price { color: #f2d177; font: bold 20px Georgia, serif; }
#mu-shop .shop-price small { display: block; color: #8c806b; font: 10px Arial, sans-serif; letter-spacing: .08em; text-transform: uppercase; }
#mu-shop .shop-buy, #mu-shop .shop-primary { padding: 10px 20px; border: 1px solid #c9a55a; border-radius: 3px; background: linear-gradient(#7a5e2a, #3a2c14);
  color: #ffe9b8; font: bold 13px Arial, sans-serif; letter-spacing: .08em; text-transform: uppercase; cursor: pointer; }
#mu-shop .shop-buy:hover, #mu-shop .shop-primary:hover { filter: brightness(1.15); }
#mu-shop .shop-buy[disabled], #mu-shop .shop-primary[disabled] { opacity: .45; cursor: default; filter: none; }
#mu-shop .shop-secondary { padding: 9px 16px; border: 1px solid #5d4a2a; border-radius: 3px; background: #15100a; color: #c9b894; font: bold 12px Arial, sans-serif; cursor: pointer; }
#mu-shop .shop-empty { grid-column: 1 / -1; padding: 60px 10px; text-align: center; color: #8c806b; }
#mu-shop .shop-notice { flex: none; margin: 10px 14px 0; padding: 9px 12px; border-radius: 3px; font-size: 13px; }
#mu-shop .shop-notice:empty { display: none; }
#mu-shop .shop-notice.ok { border: 1px solid #4f8f4a; background: #12230f; color: #c8f5c0; }
#mu-shop .shop-notice.error { border: 1px solid #a2463a; background: #2a100c; color: #ffc9bf; }
#mu-shop .shop-overlay { position: absolute; inset: 0; z-index: 3; display: none; place-items: center; background: #000c; padding: 16px; }
#mu-shop .shop-overlay.shown { display: grid; }
#mu-shop .shop-dialog { width: min(420px, 100%); padding: 18px; border: 1px solid #8a6c3a; border-radius: 6px; background: #15100a; }
#mu-shop .shop-dialog h3 { margin: 0 0 8px; color: #f2cf7a; font: bold 18px Georgia, serif; }
#mu-shop .shop-dialog p { margin: 0 0 12px; color: #c8bda9; }
#mu-shop .shop-dialog .shop-actions { display: flex; gap: 8px; justify-content: flex-end; }
#mu-shop .shop-login { display: grid; gap: 8px; margin-bottom: 12px; }
@media (max-width: 900px) {
  #mu-shop .shop-main { grid-template-columns: 170px minmax(0, 1fr); }
  #mu-shop .shop-detail { position: absolute; inset: 0; z-index: 2; border: 0; }
  #mu-shop .shop-detail:not(.shown) { display: none; }
  #mu-shop .shop-detail-close { display: block; margin: 0 0 10px auto; }
}
@media (max-width: 600px) {
  #mu-shop { padding: 0; }
  #mu-shop .shop-panel { height: 100%; border-radius: 0; }
  #mu-shop .shop-who { display: none; }
  #mu-shop .shop-main { grid-template-columns: minmax(0, 1fr); grid-template-rows: auto minmax(0, 1fr); }
  #mu-shop .shop-nav { min-width: 0; border-right: 0; border-bottom: 1px solid #2c2214; }
  #mu-shop .shop-tabs { flex-direction: row; overflow-x: auto; }
  #mu-shop .shop-tab { flex: none; }
  #mu-shop .shop-grid { grid-template-columns: repeat(auto-fill, minmax(120px, 1fr)); }
}`;

  const html = `
<div class="shop-panel" role="dialog" aria-modal="true" aria-labelledby="mu-shop-title" tabindex="-1">
  <header>
    <h2 id="mu-shop-title">Tienda</h2>
    <div class="shop-who" data-ref="who"></div>
    <div class="shop-balance"><span data-ref="coinName">Saldo</span><strong data-ref="balance">—</strong></div>
    <button type="button" class="shop-close" data-ref="close" aria-label="Cerrar">×</button>
  </header>
  <div class="shop-notice" role="status" data-ref="notice"></div>
  <div class="shop-main">
    <nav class="shop-nav">
      <input type="search" autocomplete="off" placeholder="Buscar…" aria-label="Buscar productos" data-ref="search">
      <select aria-label="Clase" data-ref="classFilter" hidden></select>
      <div class="shop-tabs" role="tablist" aria-label="Categorías de la tienda" data-ref="tabs"></div>
    </nav>
    <div class="shop-body">
      <div class="shop-heading"><h3 data-ref="heading"></h3><span class="shop-count" aria-live="polite" data-ref="count"></span></div>
      <div class="shop-grid" data-ref="grid"></div>
    </div>
    <aside class="shop-detail" data-ref="detail" aria-live="polite"></aside>
  </div>
  <div class="shop-overlay" data-ref="confirm">
    <div class="shop-dialog">
      <h3>Confirmar compra</h3>
      <p data-ref="confirmText"></p>
      <div class="shop-actions">
        <button type="button" class="shop-secondary" data-ref="confirmCancel">Cancelar</button>
        <button type="button" class="shop-primary" data-ref="confirmBuy">Comprar</button>
      </div>
    </div>
  </div>
  <div class="shop-overlay" data-ref="login">
    <form class="shop-dialog" data-ref="loginForm">
      <h3>Entrar a la tienda</h3>
      <p>Usa la cuenta con la que juegas.</p>
      <div class="shop-login">
        <input autocomplete="username" placeholder="Usuario" maxlength="10" aria-label="Usuario" data-ref="loginUser">
        <input type="password" autocomplete="current-password" placeholder="Contraseña" maxlength="20" aria-label="Contraseña" data-ref="loginPass">
      </div>
      <p class="shop-login-error" data-ref="loginError" style="color:#ffb3a6;min-height:1.2em;margin:0 0 8px"></p>
      <div class="shop-actions">
        <button type="button" class="shop-secondary" data-ref="loginCancel">Cerrar</button>
        <button type="submit" class="shop-primary" data-ref="loginSubmit">Entrar</button>
      </div>
    </form>
  </div>
</div>`;

  const style = document.createElement("style");
  style.textContent = css;
  document.head.appendChild(style);

  const button = document.createElement("button");
  button.type = "button";
  button.id = "mu-shop-button";
  button.textContent = "✦ Tienda";
  button.title = "Abrir la tienda";
  document.body.appendChild(button);

  const root = document.createElement("div");
  root.id = "mu-shop";
  root.innerHTML = html;
  document.body.appendChild(root);
  const ui = {};
  for (const element of root.querySelectorAll("[data-ref]")) ui[element.dataset.ref] = element;

  const state = {
    open: false,
    catalog: null,
    account: null,
    category: "",
    classFilter: "",
    selected: "", // the code of the product shown in the detail
    detailShown: false, // on narrow screens the detail covers the list until "Volver"
    pending: null, // { product, requestId }: a purchase whose answer is still awaited, or to be sent again
    busy: false,
  };

  // ---- Session ---------------------------------------------------------------------------------------------------
  // The token is kept with its login name: when the page logged in with another account since, it's dropped.
  function readToken() {
    try {
      const saved = JSON.parse(sessionStorage.getItem(kTokenKey) || "null");
      const current = window.muWebSession && window.muWebSession.read();
      if (!saved || typeof saved.token !== "string") return "";
      if (current && current.username.toLowerCase() !== String(saved.username).toLowerCase()) return "";
      return saved.token;
    } catch (error) {
      return "";
    }
  }
  function writeToken(token, username) {
    try {
      if (token) sessionStorage.setItem(kTokenKey, JSON.stringify({ token, username }));
      else sessionStorage.removeItem(kTokenKey);
    } catch (error) {
      // Storage unavailable: the shop logs in again on the next opening.
    }
  }

  class ShopError extends Error {
    constructor(status, code, message, payload) {
      super(message);
      this.status = status;
      this.code = code;
      this.payload = payload;
    }
  }

  async function request(path, options = {}) {
    const headers = { Accept: "application/json" };
    if (options.body !== undefined) headers["Content-Type"] = "application/json";
    const token = readToken();
    if (options.auth && token) headers.Authorization = "Bearer " + token;
    let response;
    try {
      response = await fetch(kApi + path, {
        method: options.method || "GET",
        headers,
        body: options.body === undefined ? undefined : JSON.stringify(options.body),
        cache: "no-store",
        credentials: "omit",
      });
    } catch (error) {
      throw new ShopError(0, "network", "No hay conexión con la tienda.", null);
    }
    let payload = null;
    try { payload = await response.json(); } catch (error) { payload = null; }
    if (!response.ok) {
      const code = (payload && payload.error) || (response.status === 404 ? "shop_disabled" : "http_" + response.status);
      throw new ShopError(response.status, code, kErrors[code] || "La tienda no respondió (" + response.status + ").", payload);
    }
    return payload;
  }

  async function logIn(username, password) {
    const answer = await request("/session", { method: "POST", body: { username, password } });
    writeToken(answer.token, username);
  }

  // A session, from the token kept or the account of the page; false when the player has to log in by hand.
  async function ensureSession() {
    if (readToken()) return true;
    const saved = window.muWebSession && window.muWebSession.read();
    if (!saved) return false;
    await logIn(saved.username, saved.password);
    return true;
  }

  // Runs a request which needs the session, and logs in again once when the plugin forgot the token (a restart).
  async function withSession(run) {
    if (!(await ensureSession())) throw new ShopError(401, "login_required", "", null);
    try {
      return await run();
    } catch (error) {
      if (error.code !== "invalid_session") throw error;
      writeToken("");
      if (!(await ensureSession())) throw new ShopError(401, "login_required", "", null);
      return run();
    }
  }

  // ---- Rendering -------------------------------------------------------------------------------------------------
  function el(tag, className, text) {
    const element = document.createElement(tag);
    if (className) element.className = className;
    if (text !== undefined) element.textContent = text;
    return element;
  }

  function coinText(amount) {
    return amount === null || amount === undefined ? "—" : Number(amount).toLocaleString("es") + " " + (state.catalog ? state.catalog.coinName : "");
  }

  function notice(text, tone) {
    ui.notice.textContent = text || "";
    ui.notice.className = "shop-notice" + (text ? " " + (tone || "error") : "");
  }

  function renderAccount() {
    const account = state.account;
    ui.coinName.textContent = state.catalog ? state.catalog.coinName : "Saldo";
    ui.balance.textContent = account ? Number(account.balance).toLocaleString("es") : "—";
    ui.who.replaceChildren();
    if (account && account.character) {
      ui.who.append("Se entrega en el inventario de ");
      ui.who.append(el("strong", "", account.character));
    } else if (account) {
      ui.who.textContent = "Entra al juego con un personaje para recibir los objetos.";
    }
  }

  // The pictures of the items are those of OpenMU's admin panel (item_<group>_<number>_<level>[_a|_e].png, the level
  // rounded down to 0, 3, 5, … 15, _a ancient and _e excellent), copied beside the page in shop-items/. Not every
  // item has every level or kind: the picture falls back to the plain one, then to level 0, then to a glyph.
  const kImageLevels = [15, 13, 11, 9, 7, 5, 3, 0];
  const kMissingImages = new Set();
  function imageUrls(item) {
    const level = kImageLevels.find((value) => value <= (Number(item.level) || 0)) || 0;
    const base = "shop-items/item_" + item.group + "_" + item.number + "_";
    const suffix = item.ancientSet ? "_a" : item.excellentOptions ? "_e" : "";
    return [...new Set([base + level + suffix, base + level, base + "0" + suffix, base + "0"].map((url) => url + ".png"))];
  }
  function itemImage(item, glyphText) {
    const box = document.createDocumentFragment();
    const glyph = el("span", "shop-glyph", glyphText || (item ? item.name.charAt(0) : "✦"));
    box.append(glyph);
    if (!item) return box;
    const urls = imageUrls(item).filter((url) => !kMissingImages.has(url));
    if (!urls.length) return box;
    const image = new Image();
    image.alt = "";
    image.decoding = "async";
    image.hidden = true;
    let index = 0;
    image.onload = () => { image.hidden = false; glyph.remove(); };
    image.onerror = () => {
      kMissingImages.add(urls[index]);
      index++;
      if (index < urls.length) image.src = urls[index];
      else image.remove();
    };
    image.src = urls[0];
    box.append(image);
    return box;
  }

  // The colour of a name as in the game: ancient, excellent, or a high level.
  function nameClass(item) {
    if (!item) return "";
    if (item.ancientSet) return "name-anc";
    if (item.excellentOptions) return "name-exc";
    return item.level >= 7 ? "name-high" : "";
  }

  function productClasses() {
    const classes = new Set();
    for (const category of state.catalog.categories) {
      for (const product of category.products) for (const name of product.classes) classes.add(name);
    }
    return Object.keys(kClassNames).filter((name) => classes.has(name));
  }

  function renderFilters() {
    const classes = productClasses();
    ui.classFilter.hidden = classes.length < 2;
    ui.classFilter.replaceChildren();
    const all = el("option", "", "Todas las clases");
    all.value = "";
    ui.classFilter.append(all);
    for (const name of classes) {
      const option = el("option", "", kClassNames[name] || name.toUpperCase());
      option.value = name;
      ui.classFilter.append(option);
    }
    if (!classes.includes(state.classFilter)) state.classFilter = "";
    ui.classFilter.value = state.classFilter;
  }

  function currentCategory() {
    const categories = state.catalog ? state.catalog.categories : [];
    return categories.find((item) => item.code === state.category) || categories[0] || null;
  }

  function renderTabs() {
    ui.tabs.replaceChildren();
    const categories = state.catalog.categories;
    if (!categories.some((category) => category.code === state.category)) state.category = categories.length ? categories[0].code : "";
    for (const category of categories) {
      const tab = el("button", "shop-tab");
      tab.type = "button";
      tab.setAttribute("role", "tab");
      tab.dataset.category = category.code;
      tab.setAttribute("aria-selected", String(category.code === state.category));
      tab.append(el("span", "", category.name), el("small", "", String(category.products.length)));
      ui.tabs.append(tab);
    }
  }

  function visibleProducts(category) {
    const query = ui.search.value.trim().toLowerCase();
    return category.products.filter((product) => {
      if (state.classFilter && product.classes.length && !product.classes.includes(state.classFilter)) return false;
      if (!query) return true;
      const text = [product.name, product.description, ...product.items.map((item) => item.name + " " + (item.setName || ""))].join(" ").toLowerCase();
      return text.includes(query);
    });
  }

  // The picture of a product: its item, or for several a mosaic of up to four.
  function productSlot(product) {
    const slot = el("div", "shop-slot");
    const items = product.items.slice(0, 4);
    if (items.length > 1) {
      slot.classList.add("mosaic");
      slot.style.setProperty("--cols", "2");
      for (const item of items) {
        const cell = el("div", "");
        cell.style.cssText = "display:grid;place-items:center";
        cell.append(itemImage(item));
        slot.append(cell);
      }
      slot.append(el("span", "shop-pieces", product.items.length + " piezas"));
    } else {
      slot.append(itemImage(items[0]));
    }
    return slot;
  }

  function renderGrid() {
    ui.grid.replaceChildren();
    const category = currentCategory();
    if (!category) {
      ui.heading.textContent = "";
      ui.count.textContent = "";
      ui.grid.append(el("div", "shop-empty", "La tienda no tiene productos por ahora."));
      renderDetail();
      return;
    }
    ui.heading.textContent = category.name;
    const matches = visibleProducts(category);
    ui.count.textContent = matches.length === category.products.length ? matches.length + " productos" : matches.length + " de " + category.products.length;
    if (!matches.some((product) => product.code === state.selected)) state.selected = matches.length ? matches[0].code : "";
    if (!matches.length) ui.grid.append(el("div", "shop-empty", category.products.length ? "Ningún producto coincide." : "Esta categoría está vacía."));
    for (const product of matches) {
      const tile = el("button", "shop-tile");
      tile.type = "button";
      tile.dataset.product = product.code;
      tile.setAttribute("aria-pressed", String(product.code === state.selected));
      tile.append(productSlot(product));
      tile.append(el("div", "shop-tile-name " + (product.items.length === 1 ? nameClass(product.items[0]) : ""), product.name));
      const price = el("div", "shop-tile-price", Number(product.price).toLocaleString("es") + " ");
      price.append(el("small", "", state.catalog.coinName));
      tile.append(price);
      ui.grid.append(tile);
    }
    renderDetail();
  }

  // The lines of an item as the game's tooltip shows them.
  function tooltipLines(box, item, withName) {
    const line = (text, className) => box.append(el("div", className || "t-line", text));
    if (withName) line((item.setName ? item.setName + " " : "") + item.name + (item.level ? " +" + item.level : ""), "t-name " + nameClass(item));
    if (item.skill) line("Skill", "t-blue");
    if (item.luck) line("Luck (probabilidad de crítico +5%)", "t-blue");
    if (item.optionLevel) line("Opción adicional +" + item.optionLevel * 4, "t-blue");
    for (const text of item.options || []) {
      if (text.startsWith("Excelente: ")) line(text.slice(11), "t-exc");
      else line(text, "t-extra");
    }
    if (!item.options || !item.options.some((text) => text.startsWith("Excelente: "))) {
      const count = (Number(item.excellentOptions) >>> 0).toString(2).replace(/0/g, "").length;
      if (count) line(count + " opciones excelentes", "t-exc");
    }
  }

  function renderDetail() {
    ui.detail.replaceChildren();
    const product = state.selected ? findProduct(state.selected) : null;
    ui.detail.classList.toggle("shown", !!product && state.detailShown);
    if (!product) {
      ui.detail.append(el("div", "shop-empty", "Elige un producto."));
      return;
    }
    const scroll = el("div", "shop-detail-scroll");
    const back = el("button", "shop-secondary shop-detail-close", "← Volver");
    back.type = "button";
    back.dataset.action = "back";
    scroll.append(back, productSlot(product));
    const tip = el("div", "shop-tooltip");
    if (product.items.length === 1) {
      const item = product.items[0];
      tip.append(el("div", "t-name " + nameClass(item), product.name));
      tooltipLines(tip, item, false);
      if (item.setName) {
        tip.append(el("div", "t-gap"));
        tip.append(el("div", "t-anc", "Set ancient " + item.setName + (item.ancientBonusLevel ? " · bonus +" + item.ancientBonusLevel * 5 : "")));
      }
    } else {
      tip.append(el("div", "t-name", product.name));
      const sets = [...new Set(product.items.filter((item) => item.setName).map((item) => item.setName))];
      for (const name of sets) tip.append(el("div", "t-anc", "Set ancient " + name));
      for (const item of product.items) {
        const piece = el("div", "shop-piece");
        const picture = el("div", "");
        picture.style.cssText = "display:grid;place-items:center;width:34px;height:34px";
        picture.append(itemImage(item));
        const lines = el("div", "");
        lines.append(el("div", nameClass(item), item.name + (item.level ? " +" + item.level : "")));
        const parts = [];
        if (item.skill) parts.push("Skill");
        if (item.luck) parts.push("Luck");
        if (item.optionLevel) parts.push("+" + item.optionLevel * 4);
        const extra = (item.options || []).filter((text) => !text.startsWith("Excelente: "));
        if (parts.length || extra.length) lines.append(el("div", "t-blue", [...parts, ...extra].join(" · ")));
        piece.append(picture, lines);
        tip.append(piece);
      }
    }
    if (product.classes.length) {
      tip.append(el("div", "t-gap"));
      tip.append(el("div", "t-class", "Para " + product.classes.map((name) => kClassNames[name] || name).join(", ")));
    }
    scroll.append(tip);
    if (product.description) scroll.append(el("p", "shop-desc", product.description));
    const bar = el("div", "shop-buybar");
    const price = el("div", "shop-price", Number(product.price).toLocaleString("es"));
    price.prepend(el("small", "", state.catalog.coinName));
    const buy = el("button", "shop-buy", "Comprar");
    buy.type = "button";
    buy.dataset.product = product.code;
    buy.disabled = state.busy;
    bar.append(price, buy);
    ui.detail.append(scroll, bar);
  }

  function render() {
    renderAccount();
    if (!state.catalog) return;
    renderTabs();
    renderFilters();
    renderGrid();
  }

  function findProduct(code) {
    for (const category of state.catalog ? state.catalog.categories : []) {
      const product = category.products.find((item) => item.code === code);
      if (product) return product;
    }
    return null;
  }

  // ---- Loading ---------------------------------------------------------------------------------------------------
  async function loadAccount() {
    try {
      state.account = await withSession(() => request("/me", { auth: true }));
    } catch (error) {
      if (error.code === "login_required") {
        showLogin("");
      } else if (error.code === "invalid_credentials" || error.code === "account_locked" || error.code === "too_many_attempts") {
        // The account the page keeps was refused: ask for it.
        showLogin(error.message);
      } else {
        notice(error.message);
      }
      state.account = null;
    }
    renderAccount();
  }

  async function loadCatalog() {
    ui.grid.replaceChildren(el("div", "shop-empty", "Cargando la tienda…"));
    ui.detail.replaceChildren();
    try {
      state.catalog = await request("/catalog");
    } catch (error) {
      state.catalog = null;
      ui.grid.replaceChildren(el("div", "shop-empty", error.message));
      return;
    }
    render();
  }

  // ---- Purchase --------------------------------------------------------------------------------------------------
  function newRequestId() {
    if (window.crypto && crypto.randomUUID) return crypto.randomUUID();
    return "shop-" + Date.now().toString(36) + "-" + Math.random().toString(36).slice(2, 12);
  }

  function askToBuy(product) {
    if (!state.account) {
      loadAccount();
      return;
    }
    if (!state.account.character) {
      notice(kErrors.not_online);
      return;
    }
    // A purchase of the same product without an answer keeps its id, so that sending it again can't buy twice.
    if (!state.pending || state.pending.product.code !== product.code) state.pending = { product, requestId: newRequestId() };
    ui.confirmText.textContent = "¿Comprar " + product.name + " por " + coinText(product.price) + "? Se entrega en el inventario de " +
      state.account.character + ".";
    ui.confirm.classList.add("shown");
    ui.confirmBuy.focus();
  }

  async function buyPending() {
    const pending = state.pending;
    if (!pending || state.busy) return;
    ui.confirm.classList.remove("shown");
    state.busy = true;
    ui.confirmBuy.disabled = true;
    renderGrid();
    notice("Comprando " + pending.product.name + "…", "ok");
    try {
      const answer = await withSession(() => request("/purchases", {
        method: "POST",
        auth: true,
        body: { productCode: pending.product.code, requestId: pending.requestId },
      }));
      state.pending = null;
      if (state.account) {
        state.account.balance = answer.balance;
        state.account.character = answer.character || state.account.character;
      }
      notice("¡Listo! " + pending.product.name + " está en el inventario de " + (answer.character || "tu personaje") + ".", "ok");
    } catch (error) {
      // Without an answer (no connection) the purchase may have gone through: it keeps its id for the next try.
      if (error.code !== "network") state.pending = null;
      if (error.payload && typeof error.payload.balance === "number" && state.account) state.account.balance = error.payload.balance;
      notice(error.code === "network" ? "No hubo respuesta de la tienda. Vuelve a pulsar Comprar: no se cobrará dos veces." : error.message);
      if (error.code === "unknown_product") await loadCatalog();
    } finally {
      state.busy = false;
      ui.confirmBuy.disabled = false;
      renderAccount();
      renderGrid();
    }
  }

  // ---- Login dialog ----------------------------------------------------------------------------------------------
  function showLogin(message) {
    const saved = window.muWebSession && window.muWebSession.read();
    ui.loginUser.value = saved ? saved.username : ui.loginUser.value;
    ui.loginPass.value = "";
    ui.loginError.textContent = message || "";
    ui.login.classList.add("shown");
    (ui.loginUser.value ? ui.loginPass : ui.loginUser).focus();
  }

  ui.loginForm.addEventListener("submit", async (event) => {
    event.preventDefault();
    const username = ui.loginUser.value.trim();
    const password = ui.loginPass.value;
    if (!username || !password) return;
    ui.loginSubmit.disabled = true;
    ui.loginError.textContent = "";
    try {
      await logIn(username, password);
      ui.login.classList.remove("shown");
      await loadAccount();
    } catch (error) {
      ui.loginError.textContent = error.message;
    } finally {
      ui.loginSubmit.disabled = false;
    }
  });
  ui.loginCancel.addEventListener("click", () => ui.login.classList.remove("shown"));

  // ---- Opening and closing ---------------------------------------------------------------------------------------
  let lastFocus = null;
  async function openShop() {
    if (state.open) return;
    state.open = true;
    lastFocus = document.activeElement;
    document.body.classList.add("mu-shop-open");
    notice("");
    root.querySelector(".shop-panel").focus({ preventScroll: true });
    await loadCatalog();
    await loadAccount();
  }

  function closeShop() {
    if (!state.open) return;
    state.open = false;
    ui.confirm.classList.remove("shown");
    ui.login.classList.remove("shown");
    document.body.classList.remove("mu-shop-open");
    if (document.activeElement && root.contains(document.activeElement)) document.activeElement.blur();
    const canvas = document.getElementById("canvas");
    if (canvas) canvas.focus({ preventScroll: true });
    else if (lastFocus && lastFocus.focus) lastFocus.focus({ preventScroll: true });
  }

  button.addEventListener("click", openShop);
  ui.close.addEventListener("click", closeShop);
  ui.confirmCancel.addEventListener("click", () => ui.confirm.classList.remove("shown"));
  ui.confirmBuy.addEventListener("click", buyPending);
  ui.tabs.addEventListener("click", (event) => {
    const tab = event.target.closest(".shop-tab");
    if (!tab) return;
    state.category = tab.dataset.category;
    state.selected = "";
    state.detailShown = false;
    renderTabs();
    renderGrid();
  });
  ui.grid.addEventListener("click", (event) => {
    const tile = event.target.closest(".shop-tile");
    if (!tile) return;
    state.selected = tile.dataset.product;
    state.detailShown = true;
    for (const other of ui.grid.querySelectorAll(".shop-tile")) other.setAttribute("aria-pressed", String(other === tile));
    renderDetail();
  });
  ui.detail.addEventListener("click", (event) => {
    if (event.target.closest("[data-action=back]")) {
      state.detailShown = false;
      renderDetail();
      return;
    }
    const buy = event.target.closest(".shop-buy");
    if (!buy || buy.disabled) return;
    const product = findProduct(buy.dataset.product);
    if (product) askToBuy(product);
  });
  ui.search.addEventListener("input", renderGrid);
  ui.classFilter.addEventListener("change", () => {
    state.classFilter = ui.classFilter.value;
    renderGrid();
  });
  root.addEventListener("click", (event) => { if (event.target === root) closeShop(); });

  // The game listens for keys on the page: what is typed in the shop stays in it. Escape closes the dialog on top,
  // then the shop.
  for (const type of ["keydown", "keyup", "keypress"]) {
    root.addEventListener(type, (event) => {
      if (type === "keydown" && event.key === "Escape") {
        if (ui.login.classList.contains("shown")) ui.login.classList.remove("shown");
        else if (ui.confirm.classList.contains("shown")) ui.confirm.classList.remove("shown");
        else closeShop();
      }
      event.stopPropagation();
    });
  }
  for (const type of ["pointerdown", "pointerup", "mousedown", "mouseup", "wheel", "touchstart", "touchend"]) {
    root.addEventListener(type, (event) => event.stopPropagation(), { passive: true });
  }

  // The button shows while the game's main scene runs; leaving it (a change of character or server) closes the shop.
  setInterval(() => {
    const scene = window.Module && Module._mu_web_scene ? Module._mu_web_scene() : -1;
    const inGame = scene === kMainScene;
    document.body.classList.toggle("mu-shop-available", inGame);
    if (!inGame) closeShop();
  }, kScenePollMs);

  window.muShop = { open: openShop, close: closeShop };
})();
