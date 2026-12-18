# DinoStone-ModLoader

## Objetivo

Que la comunidad del juego en el celular pueda crear sus propios mods.

La idea es que quien tenga algo en mente pueda concentrarse en eso, sin tener que resolver por su cuenta cómo meterlo en el juego.

## Motivación

Cada jugador se imagina un arca un poco distinto: con otras criaturas, otros objetos, otras reglas u otras comodidades. Ninguna versión del juego puede contentar a todos, pero una comunidad con herramientas puede armar lo que cada uno busca.

DinoStone quiere ser ese punto de partida. Que una idea no muera porque para probarla había que saber demasiado, y que el trabajo que alguien ya resolvió no tenga que resolverlo de nuevo el siguiente.

## A quién apunta ( °ヮ° ) ?

- A quien quiere crear un mod y tiene más ideas que conocimientos técnicos.
- A quien programa y quiere llegar más lejos.
- A quien quiere mejorar el cargador para que los demás puedan hacer más.

## Principios

### Agregar antes que reemplazar

El juego original es la base. Los mods suman sobre ella, para que probar algo nuevo no signifique perder lo que ya estaba.

### Lo genérico va al cargador

Una pieza entra al cargador solo si puede servirle a cualquier mod. Si sirve para uno solo, su lugar es ese mod.

### Cada mod es dueño de sus decisiones

El cargador pone las herramientas. El contenido, las reglas y la forma de usarlas las decide quien crea el mod.

### Ningún mod es obligatorio

El cargador no depende de un mod en particular, ni da por sentado cuál está usando cada persona.

### El repositorio tiene solo lo propio del proyecto

No incluye recursos del juego ni mods.

## Participar

El proyecto crece según lo que la comunidad necesite. Si al cargador le falta algo para tu idea, sumalo pensando también en las ideas de los demás.

Al aportar: ૮₍ ˃ ⤙ ˂ ₎ა

- Buscá la solución general antes que el atajo para un caso.
- Cuidá que lo que ya usan otros mods siga sirviendo.
- Explicá para qué sirve lo que agregás, así otros pueden aprovecharlo.
- Ante la duda sobre cómo se comporta algo, la referencia es el código.


## requisitos de build ∘ ∘ ∘ ( °ヮ° ) ?


-- apk original de la versión 2.x.x.29 en /apk/original (debe crear la ruta a mano)

## gradle y agp

-- gradle 9.9.4 agp 8.5.2 probados ,si usas otro y falla ,no me hago responsable

## gradlew y wrappers

-- no hay ,ni va a haber
-- el programa usa gradle assembledebug puesto que fue pensado para termux donde gradle se instala directamente en la terminal y gradlew baja aapt2 de x86

## java ,make ,cmake ,clang ,ninja
 
-- se usa java 21 y es compatible hasta con java 8 ,make ,cmake ,clang ,ninja ,se usan los del ndk de android ndk 30

## android sdk ,android ndk

-- se usa android sdk 37 con android ndk r30 ,si tienes sdk37.0 ,renombralo o cambialo en el build.gradle


## E FIN
hasta aquí llega este documento 
este documento y el código que aquí se sirve fue escrito con cariño por manos humanas ,no se niega ayuda de la ia ,es una herramienta que debe ser aprovechada
si ves errores de redacción y o gramaticales ,se agradecería que lo comentes ,lo corregire cuando lo vea (ó﹏ò｡)

adios y gracias por leer
(づ ᴗ _ᴗ)づ♡



## ADVERTENCIA A LOS QUE USEN IA PARA O COMO AYUDA

JAMÁS USES LA IA DE GOOGLE PARA ESTO ,TE VA A INCENTIVAR A COMETER ERRORES ,VA A HACERTE BAJAR BINARIOS PARA OTRAS ARQUITECTURAS ,VA A METERTE HERRAMIENTAS QUE NO COMPILAN Y VA A HACER PARECER EL PROCESO UN INFIERNO 

paso a paso real para termux

abres claude ,es el único que vale la pena actualmente sin matarte con límites de uso (también sirve leo ,la ia de brave ,sorprendentemente funciona bien XD)

le pides que te guíe para instalar el android sdk y ndk ,estos existen compilados para termux
yo uso los del repo termuxvoid ,tiene un script automatico para todo que te lo deja tan fácil como

pkg install android-sdk android-ndk android-cmake

luego instalas java ,gradle y aapt2

pkg install gradle openjdk-21 aapt2


si no encuentra alguno ,actualiza con pkg update

agp se autoinstala en el build

si alguna herramienta falta ,instalala con pkg install nombre de la herramienta ,si no sabes cuál es ,pkg search *nombre*


 ## no o afiliado a Studio Wildcard, todo lo presente en este repositorio es código libre y o sin derechos de autor

© LexusYTG 2026-2027
