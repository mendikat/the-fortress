# The Fortress: la fuga del castillo

Un juego de acción en primera persona para MS-DOS, hecho sobre el motor **Build** de Ken Silverman. Empiezas preso en las mazmorras de una fortaleza y tienes que abrirte paso por ocho niveles hasta el salón de su Señor.

![Pantalla de título](docs/capturas/titulo.png)

- Ocho niveles, con cofres, puertas y zonas secretas.
- Nueve armas, del cuchillo y la ballesta al bazoka y el rayo tesla.
- Siete tipos de enemigos y un jefe final.
- Zonas inundadas para nadar y bucear, con oxígeno limitado y pirañas.
- Guardado de partidas, control de volumen y récord de puntos.
- Gráficos, efectos de sonido y mapas generados por código, con las herramientas incluidas en el repositorio.

## Galería

| | |
|:---:|:---:|
| ![Las mazmorras](docs/capturas/nivel1.png)<br>Nivel 1: Las mazmorras | ![El patio de armas](docs/capturas/nivel2.png)<br>Nivel 2: El patio de armas |
| ![La torre del homenaje](docs/capturas/nivel3.png)<br>Nivel 3: La torre del homenaje | ![Las murallas](docs/capturas/nivel4.png)<br>Nivel 4: Las murallas |
| ![Las catacumbas](docs/capturas/nivel5.png)<br>Nivel 5: Las catacumbas | ![El cementerio](docs/capturas/nivel6.png)<br>Nivel 6: El cementerio |
| ![Las minas de hierro](docs/capturas/nivel7.png)<br>Nivel 7: Las minas de hierro | ![El salón del Señor](docs/capturas/nivel8.png)<br>Nivel 8: El salón del Señor |

![Menú de pausa](docs/capturas/pausa.png)

### Los enemigos

| | |
|:---:|:---:|
| ![Monje tenebroso](docs/capturas/monje-tenebroso.png)<br>Monje tenebroso: ballesta | ![Monje gris](docs/capturas/monje-gris.png)<br>Monje gris: pistola |
| ![Monje azul](docs/capturas/monje-azul.png)<br>Monje azul: escopeta | ![Soldado calavera](docs/capturas/calavera.png)<br>Soldado calavera: ametralladora |
| ![Granadero](docs/capturas/granadero.png)<br>Granadero: dinamita | ![Comandante](docs/capturas/comandante.png)<br>Comandante: bazoka |

![Piraña](docs/capturas/pirana.png)

Las pirañas solo atacan en el agua. Al Señor de la Fortaleza tendrás que conocerlo en persona.

## Ejecutar el juego

No hace falta compilar nada: el repositorio incluye el juego ya compilado (`run/fort.exe`) y DOSBox Staging para Windows de 64 bits.

```sh
git clone https://github.com/mendikat/the-fortress.git
cd the-fortress
```

**Con Node.js**, desde la raíz del proyecto:

```sh
node .vscode/dosbox.js fort.exe
```

**Sin Node.js**, desde PowerShell o el símbolo del sistema:

```bat
cd run
..\vendor\dosbox\dosbox.exe --noprimaryconf --nolocalconf --conf dosbox.conf -c "mount c ." -c c: -c fort.exe --exit
```

**Desde Visual Studio Code**, abre la carpeta y elige en *Ejecutar y depurar* la opción «The Fortress: jugar sin compilar» (necesita Node.js).

**En Linux o macOS**, instala [DOSBox Staging](https://www.dosbox-staging.org/) y lanza el mismo comando desde `run/`, cambiando la ruta por tu `dosbox`.

Si el juego va a tirones, sube `cpu_cycles_protected` en `run/dosbox.conf`.

### Opciones de arranque

| Orden | Efecto |
|---|---|
| `fort.exe -nivel 3` | Empieza en el nivel indicado (1 a 8) |
| `fort.exe -armas` | Empieza con todas las armas |
| `fort.exe patio.map` | Juega solo ese mapa |

Se pueden combinar: `node .vscode/dosbox.js fort.exe -armas -nivel 3`.

## Cómo se juega

Encuentra las cuatro piezas de cada nivel para abrir el portón de salida. Registra los cofres y desconfía de algunas paredes. Bajo el agua tienes oxígeno para 20 segundos: sal a respirar antes de que se acabe.

| Tecla | Acción |
|---|---|
| Flechas, o W y S | Avanzar y retroceder |
| Flechas izquierda y derecha | Girar |
| `,` y `.` | Paso lateral a izquierda y derecha |
| Mayúsculas | Correr |
| Bloq Mayús | Correr siempre |
| A | Saltar; en el agua, subir |
| Z | Agacharse; en el agua, bucear |
| Ctrl | Disparar |
| R | Recargar |
| 1 a 9 | Elegir arma |
| Espacio, E o Intro | Abrir puertas y cofres |
| Re Pág y Av Pág, u O y L | Mirar arriba y abajo |
| Inicio | Centrar la vista |
| Esc | Menú de pausa: guardar, cargar y volumen |

En la pantalla de título, Intro empieza una partida y C carga una guardada.

## Compilar

Las instrucciones son para Windows de 64 bits. Necesitas:

- [Git para Windows](https://gitforwindows.org/), que trae Git Bash.
- [Open Watcom 2](https://github.com/open-watcom/open-watcom-v2/releases/tag/Current-build), en `vendor/watcom`. No está en el repositorio por su tamaño (más de 500 MB).
- El [SDK de .NET 10](https://dotnet.microsoft.com/download), solo si vas a regenerar los gráficos, sonidos y mapas.

**1. Instala el compilador.** Desde Git Bash, en la raíz del proyecto:

```sh
curl -L -o ow-snapshot.tar.xz https://github.com/open-watcom/open-watcom-v2/releases/download/Current-build/ow-snapshot.tar.xz
mkdir -p vendor/watcom
tar xJf ow-snapshot.tar.xz -C vendor/watcom
rm ow-snapshot.tar.xz
```

**2. Compila**, también desde Git Bash:

```sh
./build.sh
```

Es normal que el motor original dé cientos de avisos (`Warning!`). Al terminar, `run/` contiene `fort.exe` (el juego) y `build.exe` (el editor de mapas de Ken Silverman).

Para regenerar antes los gráficos, sonidos y mapas:

```sh
./build.sh --forge
```

Esta opción sobrescribe los mapas de `run/`: si has editado alguno a mano, guarda antes una copia.

En Visual Studio Code, la configuración «The Fortress: compilar y jugar» hace todo el proceso. Espera encontrar Git en `C:\Program Files\Git`.

## Estructura del proyecto

| Carpeta | Contenido |
|---|---|
| `game/` | El código del juego (`FORT.C`) |
| `engine/` | El motor Build, con pequeños cambios en `A.ASM` y `KDMENG.C` |
| `tools/forge/` | Generador en C# de texturas, personajes, sonidos y mapas |
| `run/` | El juego listo para ejecutar |
| `vendor/` | DOSBox Staging y la distribución original de Build |
| `docs/capturas/` | Las imágenes de este documento |

`FORT.C` se escribe en UTF-8; `build.sh` lo convierte a la codificación de MS-DOS (CP850) antes de compilarlo.

## Créditos y licencia

© 2026-2027 Jon Urrutia y Javi Urrutia.

"Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman. Web oficial: <http://www.advsys.net/ken>. La licencia del motor está en [BUILDLIC.TXT](engine/BUILDLIC.TXT): las obras derivadas solo pueden distribuirse gratis y por Internet, y el uso comercial requiere un acuerdo con su autor.

DOSBox Staging se distribuye con su propia [licencia](vendor/dosbox/LICENSE.txt).
