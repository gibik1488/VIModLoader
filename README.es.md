<p align="center"><img src="assets/logo/logo.png" width="360" alt="VIModLoader"></p>

<p align="center">Ejecuta en PS5 los mods de PC de GTA VI, <b>tal como son</b>.<br>
<a href="README.md#build">Compilaciones de este fork</a> · <a href="#botones">Botones</a> · <a href="../../issues/new?template=log.yml">Envía tu registro</a> · <a href="#tu-opinión-importa">Danos tu opinión</a> · <a href="https://ko-fi.com/flashierpeak">Ko-fi</a> · <a href="README.md">English</a></p>

> **Guía de la versión original 0.36.1.** Las pruebas indicadas corresponden al proyecto original. Este fork incluye VISE, catálogo, copias de seguridad y un modo opcional para usar L1 con otras teclas. Consulta el [README del fork](README.md).

**El objetivo del proyecto es ejecutar en PS5 todos los mods de PC de GTA VI**, con los `.asi` y `.dll` originales, sin reescribirlos ni recompilarlos. Aún no llega a eso: es una beta y no todos funcionan. Los que admite hoy están [más abajo](#mods-admitidos).

> [!WARNING]
> **Esto es una beta. Habrá fallos gráficos, errores y cierres.**
> - El juego puede cerrarse sin avisar. **Guarda antes** y ten una copia de tus partidas.
> - La consola puede apagarse (kernel panic).
> - Solo para un jugador. No te conectes en línea con mods.

## Novedades de la beta 0.36.1 (experimental)

> [!IMPORTANT]
> **Esta versión es experimental y hay que probarla.** Solo la hemos usado un rato y en una consola. Si prefieres algo más asentado, quédate en la [beta 0.36](https://github.com/flashierpeak/VIModLoader/releases/tag/beta-0.36).
>
> **Necesitamos tu opinión**, también si todo va bien: [envía tu registro](../../issues/new?template=log.yml) y dinos tu firmware, la versión del juego y tus mods. Lo que más nos interesa saber:
> - ¿Funciona junto con Leonida Menu?
> - Al recargar un mod, ¿vuelve o se cierra el juego?
> - ¿Arranca otra vez ps5-fg-ng?

**Funciona junto con Leonida Menu.** Antes, tus mods podían no cargar si Leonida ya estaba en marcha. Apaga su propio cargador de mods de PC (Plugin Loader Menu → PC mods), envía primero Leonida y después VIModLoader: así lo hemos probado, con Leonida v0.8.

**Tus mods, en el menú de pausa.** Abre Pausa → VIModLoader para ver los mods que están puestos y encenderlos o apagarlos. El cambio vale para la próxima vez que abras el juego.

**Recargar un mod sin cerrar el juego (experimental).** En esa misma página, pulsa Cuadrado sobre un mod y vuelve al juego: se carga otra vez, con el fichero que haya ahora en la carpeta. Si el mod está apagado, se quita; eso solo lo hemos comprobado en un ordenador. Puede cerrar el juego, así que guarda antes. No vale para Homestead, para los mods de VISE ni para un mod que estuviera apagado al abrir el juego.

Arreglado:
- **La beta 0.36 impedía arrancar ps5-fg-ng** en la versión 01.002.001 del juego. De momento solo hemos comprobado el arreglo en un ordenador.
- Los mods de VISE copiados sueltos en la carpeta de los mods cargaban, pero no hacían nada. Ahora arrancan.
- El aviso de que tus modelos no se van a ver salía sin que pasara nada malo.
- Si tus mods no caben en la memoria, ahora un aviso dice cuánto piden y cuánto hay.
- Algunas funciones de Windows que les faltaban a los mods.
- El registro dice ahora cuándo da tirones el juego y si los causa un mod, y qué mod estaba en marcha si el juego se cierra.

### De la beta 0.36

**Menús nítidos en televisores 4K.** Las letras grandes de los menús salían estiradas y borrosas. Ahora se dibujan a su tamaño real, y las ventanas pequeñas, como los avisos y las barras de Homestead, también van a 4K.

**Dos mods más:** [GTAmari](#gtamari), que lo recoge todo en una bola, y [VICEHUSTLING](#vicehustling), un negocio que se lleva desde el móvil.

**Los garajes de Homestead funcionan.** Antes se podían comprar, pero decían «0 de 0 plazas», no salían en el mapa y no se abrían.

Además:
- **Textos en ruso, chino, japonés y coreano** en los menús de los mods. Antes salían como «?».
- Los mods pierden muchos menos turnos cuando suben y bajan los fotogramas, o con un menú abierto.
- Los sonidos largos, hasta 2,5 MB, ya no congelan el mod al empezar, como en el vuelo de SuperGTA.
- **Los mods de VISE** pueden enseñar avisos, ayudas, páginas e imágenes, y usar la cartera y el banco. Probado solo con guiones nuestros.
- **`UiKit.dll` va incluida**, para los mods que dibujan sus menús con ella. Aún no hemos probado ninguno que la use.
- Los mods que piden mucha memoria encuentran más, y más mods de los que cambian funciones del juego, como en PC, pueden hacerlo.
- Se lleva mejor con Leonida Enhanced Edition.
- **Las apps que añaden los mods al móvil tienen su icono y su nombre**, como las del juego. Antes salían vacías.
- El cargador ya no se cierra cuando se abre otra aplicación en la consola.
- Para cambiar a otra versión de VIModLoader, **reinicia siempre antes la consola**. Hemos probado una forma de hacerlo sin reiniciar y apagó la consola dos de cada tres veces.

**Gracias** a [rigid94](https://github.com/rigid94) (turnos perdidos, garajes, memoria, compilar el código) y [HOTFIXEZ](https://github.com/HOTFIXEZ) (sonidos, turnos), cuyas propuestas forman parte de esta versión, a [StackOwOFlow](https://github.com/StackOwOFlow) por GTAmari, y a todos los que habéis mandado un registro.

De la beta 0.35: funciona con Homestead 0.5.3, mods en Lua hechos para ViceHook, la versión de cada mod en la página de los mods y el botón **Reset**.

## Qué hace falta

- Una PS5 con jailbreak y un cargador de ELF en el puerto 9021.
- Tu propia copia de GTA VI, en una de estas versiones:

| Versión del juego | Firmware | Estado |
|---|---|---|
| 01.003.001 | 14.42 | nuestra consola principal, probada con la beta 0.36 |
| 01.003.001 | 13.42 | nuestra segunda consola, probada con la beta 0.36.1 |
| 01.003.001 | 14.40 | un usuario ha abierto Kerosene |
| 01.002.001 | 14.42 | un usuario confirma que la beta 0.34 funciona |
| 01.002.001 | 13.42 | probada con la beta 0.36 |

Con otra versión, el juego se abre sin mods. Otros firmwares no se han probado.

## Archivos de esta versión del código

Solo se cargan mods desde `/data/GTAVI-MODS`. El USB sirve para importar archivos mediante **Install mods**. El directorio oculto `.vimodloader` contiene las partidas, los mods desactivados y la caché. Haz una copia de seguridad antes de cambiar de versión.

## Cómo se usa la versión ya compilada

1. **Cierra el juego**, y reinicia la consola si hay otra versión del cargador en marcha.
2. **Copia los mods** a `/data/GTAVI-MODS`, o a una carpeta `GTAVI-MODS` en la raíz de un USB. Copia el mod en sí, no el zip ni la descarga entera: mira [qué archivos copiar](#qué-archivos-copiar).
3. **Envía `VImodloader-beta-0.36.1.elf`** al puerto 9021, con tu programa de enviar payloads o desde un ordenador:
   ```sh
   nc -w 5 IP_DE_TU_PS5 9021 < VImodloader-beta-0.36.1.elf
   ```
4. **Espera al aviso** «Mods ready. You can open the game now.» si usas modelos de vehículos. Se preparan una sola vez: 534 modelos tardan unos 70 segundos.
5. **Abre el juego.** Un aviso dice qué mods han entrado. Para abrir cada uno, mira los [botones](#botones).

Al enviar el cargador se abre la página de los mods en el navegador de la consola. Ahí se encienden, apagan, instalan y borran, con el juego cerrado. Con el juego abierto, se encienden y apagan en Pausa → VIModLoader.

El cargador también pone un **acceso a esa página, VIModLoader,** en el apartado Multimedia de la consola. Puede tardar unos segundos en salir, y solo se abre con el cargador en marcha: no lo arranca. Si lo borras, vuelve la próxima vez que envíes el cargador.

> [!WARNING]
> VIModLoader no necesita kstuff. Si lo cargas para otra cosa: con el kstuff-NG 1.06 original, nuestra consola se apagó dos veces al abrir el juego, una de ellas sin nuestro cargador en marcha. Con [kstuff-ng-p2k 1.06.2](https://github.com/Pharaoh2k/kstuff-ng-p2k/releases/tag/v1.06-p2k.2) no ha pasado hasta ahora, pero la hemos probado pocas veces. Guarda antes.

### Qué archivos copiar

Un mod de PC viene en un zip pensado para Windows. **La PS5 no lo necesita todo.** Haz esto con cada mod:

1. **Descomprime el zip en tu ordenador.** No copies el zip a la consola (la única excepción es [Real Vehicles Pack](#real-vehicles-pack)).
2. **Ignora los instaladores:** `install.bat`, `INSTALL.cmd`, los `.exe` y `.ps1`, y también `ViceHook.dll` o `xinput1_4.dll`. Son para PC, y de eso ya se encarga VIModLoader.
3. **Copia los archivos del mod a `/data/GTAVI-MODS`**, por FTP o con un USB. Abajo tienes exactamente cuáles.

> [!IMPORTANT]
> **Casi todos los mods son un archivo y una carpeta con el mismo nombre.** Copia los dos, uno al lado del otro. Si copias solo el `.asi` o el `.dll`, puede que el mod se abra, pero sin sus imágenes, textos o datos.

Elige tu mod: [Kerosene](#kerosene) · [Homestead](#homestead) · [Fight Club VI](#fight-club-vi) · [VISE](#vise) · [SuperGTA](#supergta) · [VI Emotes](#vi-emotes) · [GTAmari](#gtamari) · [VICEHUSTLING](#vicehustling) · [Real Vehicles Pack](#real-vehicles-pack) · [Cualquier otro mod](#cualquier-otro-mod)

Debajo de cada título está la versión que hemos probado. Las más nuevas también pueden funcionar, pero sus archivos podrían venir colocados de otra forma.

#### Kerosene

*Probado: 0.14.5-alpha.* Descarga `Kerosene-<versión>-victory-darner.zip` de [su página](https://github.com/ACDevkit/Kerosene/releases). El `.asi` no se descarga suelto: está dentro del zip, en la carpeta `mods`.

| Dentro del zip | Dentro de `/data/GTAVI-MODS` |
|---|---|
| `mods/Kerosene.asi` | `Kerosene.asi` |
| `mods/Kerosene/` | `Kerosene/` |
| `install.bat`, `licenses/` … | *no hace falta* |

Si el menú se abre pero arriba no sale el logo de Kerosene, te has dejado la carpeta `Kerosene`.

#### Homestead

*Probado: 0.3.1 y 0.5.3.* Descarga `Homestead-<versión>.zip` de [su página](https://git.gtahub.st/seven/homestead/releases). No el que dice `pengvin`, ni el instalador.

| Dentro del zip | Dentro de `/data/GTAVI-MODS` |
|---|---|
| `homestead.dll` | `homestead.dll` |
| `Homestead/` | `Homestead/` |

La carpeta tiene más de 3.000 archivos pequeños, así que por FTP tarda un rato. Espera a que termine.

#### Fight Club VI

*Probado: 0.3.13-beta.* Descarga el zip de [su página](https://github.com/eyedeuh/Fight-Club-VI/releases).

| Dentro del zip | Dentro de `/data/GTAVI-MODS` |
|---|---|
| `fight_club.dll` | `fight_club.dll` |
| `FightClub/` | `FightClub/` |

En la página de VIModLoader, la carpeta `FightClub` sale aparte y dice «There is nothing here VIModLoader can use». Es normal: déjala ahí, el mod la necesita.

#### VISE

Este fork instala los archivos de VISE que falten en `VISE/plugins/` y `VISE/scripts/lib/`.

#### SuperGTA

*Probado: 1.2.11. Necesita [VISE](#vise).* Descarga el zip que dice `without-VISE` de [su página](https://github.com/iDannyMZ/SuperGTA/releases). Crea en la consola una carpeta llamada `SuperGTA` y mete dentro las dos carpetas, enteras:

| Dentro del zip | Dentro de `/data/GTAVI-MODS` |
|---|---|
| `mods/` | `SuperGTA/mods/` |
| `packages/` | `SuperGTA/packages/` |
| `INSTALL.cmd`, `setup/` … | *no hace falta* |

#### VI Emotes

*Probado: 1.2.1. Necesita [VISE](#vise).* Descárgalo de [su página](https://github.com/skicarver522/VI-Emotes/releases). Crea en la consola una carpeta llamada `VI-Emotes` y mete dentro las dos carpetas, enteras:

| Dentro del zip | Dentro de `/data/GTAVI-MODS` |
|---|---|
| `plugins/` | `VI-Emotes/plugins/` |
| `scripts/` | `VI-Emotes/scripts/` |

#### GTAmari

*Probado: 0.1.2.* Descárgalo de [su página](https://github.com/StackOwOFlow/GTAmari/releases). También necesita `ViceLua.asi`, de [ViceHook](https://github.com/0x000NULL/vicehook). Crea en la consola una carpeta llamada `GTAmari`:

| Qué | Dentro de `/data/GTAVI-MODS` |
|---|---|
| todo lo de su zip (`asi/`, `scripts/`, `vicemod.json`) | `GTAmari/` |
| `ViceLua.asi`, de ViceHook | `GTAmari/mods/ViceLua.asi` |

#### VICEHUSTLING

*Probado: 1.7.1. Necesita [VISE](#vise).* Descárgalo de [su página](https://github.com/Sylvester404/VICEHUSTLING/releases):

| Dentro del zip | Dentro de `/data/GTAVI-MODS` |
|---|---|
| `bin/plugins/` | `VICEHUSTLING/plugins/` |
| `bin/scripts/` | `VICEHUSTLING/scripts/` |

La biblioteca se instala en `VISE/scripts/lib/` al iniciar el gestor.

#### Real Vehicles Pack

*Probado: 1.0.0-wip.* Este es distinto: **copia los archivos tal como los descargas.** No unas las dos partes ni descomprimas el zip. Descarga estos tres de [su página](https://github.com/Politohh/gta6-real-vehicles-pack/releases) (3,7 GB) y ponlos en una carpeta para ellos solos:

| Lo que descargas | Dentro de `/data/GTAVI-MODS` |
|---|---|
| `levels.o6tail.part1` | `Real Vehicles Pack/levels.o6tail.part1` |
| `levels.o6tail.part2` | `Real Vehicles Pack/levels.o6tail.part2` |
| `pack-extras.zip` | `Real Vehicles Pack/pack-extras.zip` |

Con el juego cerrado, el cargador convierte los vehículos una sola vez y enseña cómo va. Espera al aviso «Mods ready. You can open the game now.»

#### Cualquier otro mod

Descomprímelo y busca el archivo `.asi` o `.dll` con el nombre del mod:

- **Al lado hay una carpeta con el mismo nombre:** copia los dos a `/data/GTAVI-MODS`, como en Kerosene.
- **Trae carpetas `plugins`, `scripts` o `packages`:** crea una carpeta con el nombre del mod y mételas dentro, enteras, como en SuperGTA. Seguramente también necesite [VISE](#vise).
- **Es un mod en Lua para ViceHook** (archivos `.lua` o `.luau`): copia su carpeta `scripts` a `/data/GTAVI-MODS` y, a su lado, `ViceLua.asi`, de [ViceHook](https://github.com/0x000NULL/vicehook).
- **Solo trae un instalador**, sin ningún `.asi` ni `.dll` dentro: busca una descarga manual en la página del mod.

#### Cómo queda con todo puesto

```
/data/GTAVI-MODS/
  Kerosene.asi
  Kerosene/
  homestead.dll
  Homestead/
  fight_club.dll
  FightClub/
  VISE/
    plugins/
      vise-luau.asi
  SuperGTA/
    mods/
    packages/
  VI-Emotes/
    plugins/
    scripts/
  Real Vehicles Pack/
    levels.o6tail.part1
    levels.o6tail.part2
    pack-extras.zip
```

No hacen falta todos. **Empieza con uno**, comprueba que funciona y luego añade el siguiente.

**Para comprobarlo:** abre la página de VIModLoader. Cada mod que has copiado tiene que salir en la lista, y debajo de su nombre tiene que poner **On**. Si pone **Off**, pulsa **Turn on**. Si un mod no sale en la lista, sus archivos no están en su sitio.

## Mods admitidos

Probados en una consola real con los archivos originales. **No se incluye ningún mod**: descarga cada uno de su autor, con sus condiciones.

| Mod | Qué funciona | Qué falta |
|---|---|---|
| **Kerosene** | menú, vehículos, personas, armas, spooner | no se ha repasado cada opción |
| **Homestead** | comprar y amueblar casas, viajar, garaje, taller | dormir y gimnasio, apagados: las camas de tus casas aún no funcionan; sin carteles «For Sale», app del móvil ni sonido propio |
| **Fight Club VI** | noches completas, con público y peleas | bajan los fotogramas; sin premios en dinero |
| **SuperGTA** (necesita VISE) | vuelo, láser y golpes | |
| **VI Emotes** (necesita VISE) | bailes, solo y en grupo | |
| **GTAmari** | recoger cosas, el contador, el tiempo y la cámara; al apagarlo, todo vuelve a su sitio | la bola muy grande no se ha comprobado; el personaje se mueve a saltitos, porque el mod lo hace así |
| **VICEHUSTLING** (necesita VISE) | su app del móvil y sus páginas | al abrir la app asoma un instante la pantalla de bloqueo del móvil (es del mod); comprar, vender y las casas, solo comprobado en un ordenador |
| **Real Vehicles Pack** | sus 534 modelos | algunos traen fallos que también tienen en PC |

**VISE** lo necesitan los mods hechos con guiones Luau, y el cargador avisa si falta. Mira [dónde ponerlo](#vise).

**Cualquier otro mod** puede funcionar, funcionar a medias o cerrar el juego. Si pruebas uno, [cuéntanos cómo ha ido](#tu-opinión-importa).

## Botones

Cómo se abre cada mod admitido con el mando de PS5, ya en la partida y con el control del personaje. Son los botones que traen los mods: si los cambias en sus ajustes, valen los tuyos.

| Mod | Cómo se abre |
|---|---|
| **Kerosene** | **R1 + cruceta izquierda** |
| **Homestead** | A pie, **panel táctil + Options** (la tecla H): aprieta el panel, mantenlo apretado y pulsa Options. En la 0.3.1 también vale mantener **L3 + R3**, o su fila en Ajustes. **Desde la 0.4.0 esa fila no existe:** la quitó el autor |
| **SuperGTA** | **R1 + cruceta arriba**. La primera vez, su menú se abre solo |
| **VI Emotes** | Mantén **cruceta izquierda**, a pie |
| **GTAmari** | **L1 + cruceta abajo**, para encenderlo y apagarlo |
| **VICEHUSTLING** | Su app en el móvil, **TRAP** |
| **Fight Club VI** | Sin botón. A partir de las 22:00 del juego, ve a uno de sus tres sitios del mapa y habla con Abel, en la entrada |
| **Real Vehicles Pack** | Sin botón. Sus modelos sustituyen a los vehículos del juego |

L3 y R3 son apretar los sticks.

**Kerosene**

| Acción | Botones |
|---|---|
| Moverse, elegir, volver | cruceta, ✕, ○ |
| Noclip | panel táctil + L2 |
| Spooner | panel táctil + ○ |

**Homestead**

| Acción | Botones |
|---|---|
| Mover el puntero | desliza un dedo por el panel táctil |
| Clic, desplazarse | aprieta el panel, desliza dos dedos |
| Editar tu casa | mantén L3 + R3 dentro de una casa tuya |
| Deshacer y rehacer al decorar | L2 + L1 y L2 + R1 |

**SuperGTA** (elige antes **Powers** en su menú)

| Acción | Botones |
|---|---|
| Despegar o aterrizar | R1 + L1 |
| Subir, bajar | R2, L2 |
| Más rápido | R1 + L3, otra vez para más velocidad |
| Salir disparado | mantén R1 + ✕ |
| Golpear o lanzar | R1 + □ |
| Agarrar o soltar | R1 + △ |
| Rayos de los ojos | mantén R1 + R2 |

Se cambian en su menú, en **Controller**, y ahí se pone botón a lo que no lo tiene. La sección **Keys** es para teclado de PC.

**VI Emotes** (con cruceta izquierda mantenida)

| Acción | Botones |
|---|---|
| Elegir un baile | stick derecho, y suelta la cruceta |
| Cambiar de página | L1, R1 |
| Que baile la gente de alrededor, o que pare | △ |
| Cerrar sin bailar | ○ |
| Pararlo todo | □ |

Al caminar también se paran casi todos los bailes.

### Mods pensados para teclado

Si un mod pide una tecla que el mando no tiene, **mantén apretado el panel táctil y pulsa el botón**:

| Tecla | Panel + | Tecla | Panel + | Tecla | Panel + |
|---|---|---|---|---|---|
| F1 | cruceta arriba | F6 | ○ | F11 | L2 |
| F2 | cruceta derecha | F7 | ✕ | F12 | R2 |
| F3 | cruceta abajo | F8 | □ | Insert | L3 |
| F4 | cruceta izquierda | F9 | L1 | Home | R3 |
| F5 | △ | F10 | R1 | H | Options |

Las demás teclas cogen solas un botón libre, y un aviso dice cuál, por ejemplo «K = Touch+R3». Los atajos con Ctrl, Alt o Mayús aún no funcionan, salvo deshacer y rehacer en los menús con puntero: L2 + L1 y L2 + R1.

## Tu opinión importa

Solo tenemos dos consolas. **Lo que nos cuentes es lo que hace mejorar el proyecto**, y decide en qué mods trabajamos después. [Abre un aviso](../../issues/new/choose), aunque todo haya ido bien (vale en español):

- **Un mod que has probado:** nombre y versión, y si funciona, funciona a medias o cierra el juego.
- **Un fallo:** qué estabas haciendo, una foto o un vídeo si se ve en pantalla, y el registro.
- **Un mod que quieres** que funcione.

Pon siempre tu firmware y la versión del juego. Los autores de mods también son bienvenidos.

## Apoya el proyecto

VIModLoader es gratis y lo seguirá siendo. Si te gusta y quieres ayudar, puedes [invitarme a un café en Ko-fi](https://ko-fi.com/flashierpeak). Contarnos cómo te va ayuda igual.

## Si algo falla

- **«This version of the game is not supported»** en la 14.40 o la 14.42: era un fallo de la beta 0.33. Usa la 0.34 o una más nueva. Si te sigue saliendo, [mándanos tu registro](../../issues/new?template=log.yml).
- Mira `/data/GTAVI-MODS/VIModLoader.log` y adjúntalo al avisar de un problema, con tu firmware, la versión del juego y los mods.
- Para saber qué mod es, apaga todos menos uno.
- Si un mod dejó de funcionar, prueba **Reset** en la página de VIModLoader, dentro de **Delete**. Lo que guardan los mods está en `/data/GTAVI-MODS/.vimodloader/saves`.
- Para cambiar de cargador, **reinicia antes la consola**.

Cómo compilarlo está en el [README en inglés](README.md#build-it-yourself).

## Licencia

Copyright (C) 2026 [flashierpeak](https://github.com/flashierpeak), autor de VIModLoader. El repositorio original es <https://github.com/flashierpeak/VIModLoader>.

Puedes usarlo, cambiarlo y compartirlo según la GPL-3.0. Si compartes tu propia versión, la licencia pide conservar los avisos de autoría, decir qué has cambiado y dar su código con la misma licencia. Y, por favor, enlaza el repositorio original.

Licencia GPL-3.0: [LICENSE](LICENSE) y [THIRD-PARTY.md](THIRD-PARTY.md). Sin relación con Rockstar Games, Take-Two ni Sony.
