# API Lua de DinoStone (`ark`)

Sacada de las líneas de registro y lectura de argumentos en `native/ModLoader`.
`[x]` = opcional. **?** = no se ve en lo revisado, falta confirmar.

## Objetos y actores

| Función | Notas |
|---|---|
| `ark.spawn(ruta, x, y, z, [yaw=0])` | Crea un actor. Yaw en grados. Retorno: puntero como entero (?) |
| `ark.model(clave, [escala=100], [x, y, z], [solido=false])` | Modelo propio. `solido=true`: colisión fija por triángulo. Retorno: ? |
| `ark.obj(nombre)` | Busca un objeto por nombre |
| `ark.find(texto, [limite=20])` | Busca objetos. Formato del retorno: ? |
| `ark.name(obj)` | Nombre de un objeto |
| `ark.scale(obj, x, y, z)` | Escala un actor |
| `ark.hide(obj, [oculto=true])` | Oculta o muestra |
| `ark.attach(hijo, padre, ...)` | Une un actor a otro. Más argumentos: ? |

## Mobs

| Función | Notas |
|---|---|
| `ark.register_mob(nombre, tabla)` | Campos y eventos de la tabla: ? |
| `ark.spawn_mob(nombre, [x, y, z], [yaw=0])` | Retorno: id del mob (?) |
| `ark.mob_pos(id)` | Posición |
| `ark.player_pos()` | Posición del jugador |
| `ark.mob_move(id, x, y, z)` | Mueve el mob. Si x, y, z son destino o dirección: ? |
| `ark.mob_health(id, ...)` | Vida. Argumentos extra: ? |
| `ark.mob_remove(id)` | Elimina el mob |

## Eventos y consola

| Función | Notas |
|---|---|
| `ark.on(evento, fn)` | Engancha un evento. Si `fn` devuelve `true`, corta (?) |
| `ark.after(evento, fn)` | Igual, pensado para después del evento |
| `ark.command(texto)` | Ejecuta un comando de consola |

## Interfaz (`ark.ui`)

| Función | Notas |
|---|---|
| `ark.ui.window(titulo, fn)` | Ventana dibujada por `fn` |
| `ark.ui.remove(titulo)` | Quita la ventana |
| `ark.ui.scale(n)` | Escala de la interfaz |
| `ark.ui.label(texto)` | Texto |
| `ark.ui.button(texto, ...)` | Botón |
| `ark.ui.toggle(texto, valor)` | Interruptor |

## Memoria, depuración y nativo

| Función | Notas |
|---|---|
| `ark.read_int(dir)`, `ark.read_float(dir)`, `ark.read_ptr(dir)` | `nil` si falla |
| `ark.write_int(dir, v)`, `ark.write_float(dir, v)` | Devuelve `true`/`false` |
| `ark.log(texto)` | Escribe en `modloader.log` |
| `ark.debug(bool)` | Modo depuración |
| `ark.spy(bool)` | Registro de eventos vistos (?) |
| `ark.native(id, funcion, [arg=""])` | Llama a un plugin `.so` |

## Cómo crear un mob

```lua
ark.register_mob("mi_mob", {
  base = "/Ruta/Del/Actor",  -- obligatorio
  model = "mi_modelo",       -- opcional: modelo propio
  scale = 100,               -- escala del modelo
  hide = true,               -- oculta la apariencia de la base (?)
  health = 5000,             -- 0 = no cambiarla
  health_stat = 0,
  character = false,         -- efecto: ?
  tick = 0.5,                -- segundos entre on_tick
  on_spawn = function(id, dt) end,
  on_tick  = function(id, dt) end,  -- dt: tiempo transcurrido
  on_death = function(id, dt) end,
})

local id = ark.spawn_mob("mi_mob", x, y, z, yaw)
```

Los valores mostrados son los predeterminados, salvo `base`, `model` y `health`.

## Permite y no permite

- Permite: crear mobs sobre un actor del juego, cambiarles el modelo y la vida, moverlos, reaccionar a su aparición, tick y muerte, y crear ventanas propias.
- No se ve ninguna función para rotar un actor ya creado. Para animar se pueden alternar poses con `ark.hide`.

## Cómo armar un mod

```
mi_mod/
  mod.json    { "api": 1, "models": { "clave": "modelo.obj" } }
  main.lua    se ejecuta al cargar
  modelo.obj
  bin/        plugins .so (opcional)
```

Los mods se cargan desde `files/mods/` del juego. La `clave` de `models` es la que recibe `ark.model`; conviene un prefijo propio para que no choque con otros mods.

## Cómo usar la interfaz

```lua
ark.ui.window("Mi mod", function(ui)
  if ui.button("Hacer algo") then ark.log("tocado") end
end)
```

La ventana empieza cerrada y se dibuja en el HUD. La función recibe `ark.ui`; `button` devuelve `true` cuando se toca. Los errores se registran como `ui 'titulo': ...` y cierran la ventana.

**Estado probado (17/12/2026):** la ventana se dibuja, pero no responde a los toques (pasan a los controles del juego). No depender de la interfaz hasta corregirlo.

## Mobs propios (sin usar criaturas del juego)

- `base = "/Script/Engine.Actor"` crea un actor vacío del motor; no reutiliza ningún dino.
- Con el cambio en `mob.h` (`m.actor = m.model`), el actor del mob pasa a ser el del modelo y `mob_move` lo mueve. **Sin probar.**
- La IA se escribe en Lua, en `on_tick(id, dt)`. No hay IA, vida ni animación heredadas.
- No hay función para rotar. La colisión solo se genera con `ark.model(..., true)`.
- El modelo OBJ usa Y como eje vertical (probado).

## Movimiento (nuevo, sin probar)

```lua
ark.register_mob("mi_mob", { model = "clave", walk = 300, range = 2000 })
ark.mob_goto(id, x, y)  -- ir a un punto (solo mobs con walk)
```

Con `walk`, el mob es un `/Script/Engine.Character` (cápsula y movimiento del motor, con gravedad y choque) y gira hacia donde camina. `walk` es la velocidad (100 = 1 m/s, máximo 600). La cápsula es la predeterminada, mucho más chica que un modelo grande. No esquiva obstáculos.
