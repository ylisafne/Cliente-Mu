# Tienda web (cliente web)

Una ventana HTML sobre el juego, solo en el cliente web, que vende ítems con todas sus opciones (por
ejemplo ancient +15 con luck y opción) por las monedas de la cuenta. Lo comprado entra **directamente en el
inventario** del personaje que está jugando: no pasa por el almacén de la cash shop.

Es aparte de la cash shop de Season 6 (tecla **X**, ver [cash-shop.md](cash-shop.md)): las dos cobran de
las mismas monedas, pero la de la X solo puede entregar ítems sin opciones.

## Para jugadores

- Dentro del juego aparece el botón **✦ Tienda** (arriba a la derecha; en el móvil, abajo en el centro).
- A la izquierda están las categorías, el buscador y, si hay productos de varias clases, el filtro por
  clase. En el centro, los productos con la imagen del ítem (un set muestra sus piezas); al elegir uno, a
  la derecha sale su detalle como el tooltip del juego (nivel, skill, luck, opción, excelentes, sockets,
  harmony, 380, set ancient) con el precio y **Comprar**. En pantallas estrechas el detalle tapa la lista
  hasta pulsar **Volver**. Las clases de cada producto las calcula el servidor a partir de sus ítems (las clases
  que el juego deja usarlos); no se eligen en el editor.
- **Comprar** pide confirmación con el precio y el personaje que lo recibe.
- Hace falta sitio en el inventario para todo el producto (un set entero, por ejemplo). Si no cabe, no se
  cobra nada.
- No se puede comprar mientras el personaje comercia, habla con un NPC o cambia de mapa.

## Cómo funciona

- `src/web/shop.js` hace la ventana entera (estilos, botón y lógica). `index.html` lo carga con la versión
  del build (`shop.js?v=…`) y CMake lo copia junto a la página (`cmake/targets/web.cmake`).
- Habla con el plugin **Web shop** de Muinca-OpenMU en `/api/shop` del mismo dominio. Los endpoints, las
  respuestas y la configuración del catálogo están en el README de ese repo.
- La sesión sale de la cuenta con la que el jugador entró en el formulario de la página (`muWebSession`):
  la tienda la manda una vez a `POST /api/shop/session` y guarda el token en el `sessionStorage` de la
  pestaña, junto al usuario. Si la página no tiene la cuenta, la tienda la pide.
- Cada compra lleva un `requestId`. Si no llega respuesta (sin conexión), el siguiente **Comprar** del
  mismo producto lo reenvía con el mismo id y el servidor no cobra dos veces.
- Los nombres van con el color del juego: ancient en turquesa, excelente en verde, +7 o más en dorado. En
  el detalle, las excelentes van en azul y los sockets, el bonus de socket, la harmony y la 380 en violeta.
- **Imágenes de los ítems**: son las del admin panel de OpenMU (las que se ven al editar el inventario de
  un personaje), en `shop-items/` junto a la página, con su mismo nombre:
  `item_<grupo>_<número>_<nivel>[_a|_e].png`, donde el nivel se redondea hacia abajo a 0, 3, 5, 7, 9, 11, 13
  o 15, `_a` es ancient y `_e` excelente. No todos los ítems tienen todas: se prueba esa, luego la normal
  del mismo nivel, luego la de nivel 0, y si no hay ninguna queda la inicial del ítem. Para ponerlas (o
  renovarlas al actualizar OpenMU), en el servidor:

  ```sh
  docker exec openmu-startup tar -C /app/wwwroot/_content/MUnique.OpenMU.Web.ItemEditor/img/items -cf - . \
    | tar -xf - -C /tmp/omu-items
  python3 scripts/web_shop_items.py /tmp/omu-items /opt/muinca-web/html/shop-items
  ```

  `scripts/web_shop_items.py` (necesita Pillow) quita el margen transparente de cada imagen, que en las de
  OpenMU suele ser casi toda la imagen, para que el ítem llene su casilla. No hace falta copiarlas desde el
  panel en el navegador: la página tiene `Cross-Origin-Embedder-Policy: require-corp` y no puede mostrar
  imágenes de otro dominio sin cabeceras CORP.
- El botón se muestra solo en la escena del juego (`mu_web_scene() == 5`); al salir de ella la tienda se
  cierra. Las teclas y clics dentro de la ventana no llegan al juego.

## Para administradores

1. Desplegar Muinca-OpenMU con el plugin y activar en el admin panel **Public registration** (ya lo usa
   el login de la página) y **Web shop**.
2. En el nginx de play.muinca.net, pasar `/api/shop/` a OpenMU igual que `/api/register` y `/api/login`.
3. Editar la tienda en el admin panel, entrando como **Administrator**: en su menú aparece **Tienda web**
   (`panel.muinca.net/webshop`). Categorías a la izquierda, productos en una tabla (precio y visible se
   cambian en la fila, se ordenan arrastrando, y marcando varios se cambian a la vez), **Añadir ítems** con
   las imágenes del juego y un preset de opciones, **Añadir set ancient**, y a la derecha el producto con
   su vista previa y sus opciones. Los cambios son un borrador (se puede deshacer) hasta **Publicar
   cambios**, que muestra el resumen, lo comprueba contra el juego y lo deja en la auditoría del panel; la
   tienda lo vende al momento. Un producto oculto deja de venderse sin borrarse. Viene con los ancient de
   Dark Wizard: 8 sets y 31 piezas.
4. Dar monedas a las cuentas desde el admin panel o con `api/accounts/{login}/cash-shop` (ver
   [cash-shop.md](cash-shop.md)).

En OpenMU 0.10.1 la opción adicional llega como máximo a **+16** (nivel 4) en los datos de Season 6; el
plugin baja a ese tope lo que pida el catálogo.
