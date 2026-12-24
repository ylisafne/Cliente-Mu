# Cash shop (tienda in-game)

La cash shop de Season 6: el jugador la abre con **X**, o con el botón de la tienda del marco principal,
y compra ítems con tres monedas de la cuenta: **WCoin (C)**, **WCoin (P)** y **Goblin Points**. Lo
comprado y lo regalado espera en el almacén de la tienda (pestañas *Almacén* y *Regalos*) hasta que el
jugador lo usa, y entonces pasa al inventario.

La ventana es `in_game_shop.rml` (RmlUi); sus diálogos son `igs_buy_package`, `igs_buy_select` e
`igs_send_gift`. Funciona igual en escritorio y en el cliente web.

## Para jugadores

- La tienda solo se abre quieto en una zona segura, sin estar comerciando ni hablando con un NPC.
- Sigue bloqueada hasta que el personaje entra al mundo: en ese momento el servidor dice qué catálogo
  mostrar.
- Un paquete con varias opciones de precio pregunta cuál comprar. Los paquetes que se pueden regalar se
  envían a otro personaje por su nombre, con un mensaje.
- Un ítem usado va al inventario, que necesita espacio libre para todo él. La Magic Backpack y la Vault
  Expansion Certificate surten efecto después de volver a elegir el personaje.

## Para administradores del servidor (OpenMU)

OpenMU tiene la cash shop desde la actualización de configuración **"Add cash shop"**. En el admin panel:

1. **Updates**: instalar *Add cash shop*. Añade a la configuración del juego el catálogo del script de
   este cliente (paquetes, productos, precios, versiones del script y del banner).
2. **Plugins**: activar *Cash shop* (`CashShopFeaturePlugIn`). Su configuración decide si se permiten
   regalos, si un jugador puede regalar a su propia cuenta y cuántos ítems caben como máximo en el
   almacén de cada cuenta. Mientras está inactivo el cliente no recibe la versión del catálogo y la tienda
   sigue bloqueada.
3. **Accounts → Cash shop coins**: dar monedas a una cuenta. Si el jugador está conectado, las recibe la
   próxima vez que la tienda muestra el saldo (al abrirla, después de una compra o de usar un ítem).
   También se pueden dar monedas con la API del admin panel (`api/accounts/{loginName}/cash-shop`), por
   ejemplo desde una página de pago.
4. Opcional: *Goblin points for play time* da Goblin Points a los jugadores conectados.

### El catálogo tiene que coincidir con el cliente

El cliente muestra nombres, precios, duraciones y descripciones de sus propios scripts; el servidor solo
manda qué versión cargar y comprueba las compras contra su catálogo. Los dos usan los mismos números de
secuencia.

| Qué | Versión que manda el servidor | Ficheros del cliente |
|---|---|---|
| Catálogo | `512.2012.084` | `Data/InGameShopScript/512.2012.084/IBSCategory.txt`, `IBSPackage.txt`, `IBSProduct.txt` |
| Banner | `583.2011.001` | `Data/InGameShopBanner/583.2011.001/IBSBanner.txt` y su imagen |

Son las versiones que configura *Add cash shop* y las que trae el cliente. Un servidor que cambie el
catálogo (un paquete nuevo, otro precio) tiene que darle una versión nueva y añadir al cliente la carpeta
del script correspondiente: la antigua descarga desde el servidor de Webzen ya no existe. Con una versión
que el cliente no tiene aparece "item shop information download failed" y la tienda sigue bloqueada.

Un paquete que no está en el catálogo del servidor se ve en la tienda pero no se puede comprar ("cannot be
bought").

### "This item is not currently available"

El servidor responde esto cuando el paquete no está a la venta en su catálogo, o cuando uno de sus
productos no tiene ítem, tiene una duración y su ítem no puede tenerla, o su plugin de entrega está
inactivo. El cliente igualmente muestra todos los paquetes de su script. La página **Cash shop catalog**
del admin panel marca los problemas de cada paquete.

*Add cash shop* por sí sola solo pone a la venta los paquetes cuyos ítems puede entregar: las character
cards de Summoner y Rage Fighter, la Magic Backpack y la Vault Expansion Certificate. Actualizaciones
posteriores de OpenMU (*Add buff items*, *Add lucky items*, *Add golden and silver boxes*, *Add reset
fruits*, los talismanes, los tickets gratuitos…) añaden los ítems del resto de paquetes y los ponen a la
venta. Un servidor sin ellas puede asignar un ítem existente a un paquete en la página del catálogo y
marcar el paquete a la venta.

La cash shop solo entrega ítems sin opciones (nivel y cantidad). Para vender ítems con opciones (ancient,
excelentes, +15…) está la [tienda web](web-shop.md) del cliente web.
