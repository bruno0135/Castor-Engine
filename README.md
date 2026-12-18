# Castor Engine

[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![OpenGL](https://img.shields.io/badge/OpenGL-4.6%20Core-orange.svg)](https://www.khronos.org/opengl/)
[![SDL3](https://img.shields.io/badge/SDL-3.x-red.svg)](https://wiki.libsdl.org/SDL3)
[![Dear ImGui](https://img.shields.io/badge/Dear%20ImGui-1.91%20Docking-purple.svg)](https://github.com/ocornut/imgui)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENCE.md)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-lightgrey.svg)]()

**Castor Engine** es un motor de videojuegos 3D desarrollado en **C++20** con una arquitectura modular por componentes (ECS-lite y Scene Graph), renderizado en **OpenGL 4.6 Core**, ventanas y eventos con **SDL3**, importación de modelos con **Assimp**, texturas con **DevIL**, matemáticas con **GLM** y un editor basado en **Dear ImGui (Docking)**.

En esta segunda entrega (**A2 - Editor del motor**) el motor ya no depende de los FBX para ejecutar: todos los recursos se compilan a un **formato binario propio** en `/Library`, se gestionan con **UUID y conteo de referencias**, y el renderizado usa **AABB, Frustum Culling y un Octree** como estructura de aceleración.

**Repositorio del proyecto**: [https://github.com/bruno0135/Castor-Engine](https://github.com/bruno0135/Castor-Engine)

---

## 👥 Miembros del Equipo

* **Bruno Gómez**: [bruno0135](https://github.com/bruno0135)
* **Víctor Pérez**: [victorpeor](https://github.com/victorpeor)
* **Mario Torrents**: [MarioTorrentsRodriguez](https://github.com/MarioTorrentsRodriguez)

---

## 🚀 Cómo usar el motor

1. Descomprime la release y ejecuta `CastorEngine/CastorEngine.exe`.
2. En el primer arranque el motor escanea `/Assets`, genera los `.meta` que falten y compila todos los recursos a `/Library` (`.cmodel`, `.cmesh`, `.ctex`). Si se borra `/Library`, se regenera entera en el siguiente arranque.
3. Se carga automáticamente la escena **StreetEnvironment** (`Assets/Scenes/StreetEnvironment.scene`). Si la escena no existe, se importa `Assets/StreetEnvironment/StreetEnvironment.fbx`, se marca como *Static* (entra en el Octree) y se guarda la escena.

### 🕹️ Controles de cámara (estilo Unity, sobre el *Scene Viewport*)

| Acción | Control |
| :--- | :--- |
| **Vuelo libre (FPS)** | Clic derecho (mantener) + mover ratón |
| **Moverse volando** | Clic derecho + `W` `A` `S` `D` |
| **Subir / bajar** | Clic derecho + `E` / `Q` |
| **Correr** | `Shift` (mantener) + `W` `A` `S` `D` |
| **Orbitar** | `Alt` + clic izquierdo (mantener) + arrastrar |
| **Desplazar (pan)** | Botón central (mantener) + arrastrar |
| **Zoom** | Rueda del ratón |
| **Enfocar el seleccionado** | `F` (con animación suave) |
| **Resetear la cámara** | Menú `Camera` → `Reset Camera` |

### 🖱️ Selección y edición

| Acción | Control |
| :--- | :--- |
| **Seleccionar un GameObject en el mundo** | Clic izquierdo en el *Scene Viewport* (raycast acelerado con Octree + test rayo-triángulo). El seleccionado se resalta con su AABB en amarillo |
| **Seleccionar en la jerarquía** | Clic en el panel *Hierarchy* |
| **Cambiar de padre (reparent)** | Arrastrar un GameObject sobre otro en la jerarquía (se conserva la transformación en el mundo) |
| **Desvincular** | Arrastrar al espacio vacío bajo la jerarquía o menú contextual |
| **Reordenar entre hermanos** | Clic derecho sobre un nodo → `Move Up` / `Move Down` |
| **Crear vacío / crear hijo / borrar** | Botones `+ Create Empty` y `Delete Selected`, o clic derecho sobre un nodo |
| **Editar nombre, activo, Static y Transform** | Panel *Inspector* (posición, rotación y escala locales; la rotación se guarda como cuaternión y se edita en grados; la transformación global se muestra en solo lectura) |
| **Activar / desactivar o quitar un componente** | Casilla `Enabled` y botón `X` en la cabecera de cada componente del *Inspector* |
| **Cambiar malla o textura** | Arrastrar una malla o textura desde la ventana *Assets* a las ranuras del componente en el *Inspector*, o soltar una textura desde el explorador de Windows con un objeto seleccionado |
| **Cámara como componente** | Añadir el componente `Camera` a un GameObject y editar FOV, near/far, aspect ratio y proyección en el *Inspector* |

### 🎥 Frustum culling con la cámara de la escena

La escena de ejemplo incluye un GameObject **`Main Camera`**. Su frustum se dibuja en amarillo, y desde la cámara del editor solo se ven los objetos que quedan dentro de él: lo que está fuera no se dibuja.

* Selecciona `Main Camera` y muévela o gírala en el *Inspector*: los objetos aparecen al entrar en el frustum y desaparecen al salir.
* En el componente `Camera`, la casilla *Usar para Frustum Culling en Editor* activa o desactiva este modo. Sin cámara de escena, el culling se hace con la cámara del editor.
* La pestaña *Configuration* muestra cuántas mallas se dibujan y cuántas se descartan.
* Se puede crear otra cámara con `GameObject` → `Camera`.

### ▶️ Simulación (barra superior)

| Acción | Botón | Atajo |
| :--- | :--- | :--- |
| **Play** (guarda el estado de la escena) | `Play` | `Ctrl+P` |
| **Pausa / reanudar** | `Pause` | `Ctrl+Shift+P` |
| **Avanzar un frame** | `Step` | `Ctrl+Alt+P` |
| **Stop** (restaura exactamente la escena original) | `Stop` | `Ctrl+P` |

Mientras se está en Play la barra de menú se tiñe de color, no se puede guardar la escena y los objetos *Static* no se pueden mover.

La pestaña **`Time`** de la ventana *Configuration* muestra los dos relojes: el **reloj de juego** (frames, tiempo y delta afectados por Play/Pausa y por la escala) y el **reloj real** (desde el arranque, no se detiene). La **escala de tiempo** se ajusta entre 0x y 4x (botón `1x` para restablecerla).

### 💾 Escenas

* `File` → `Save Scene` (`Ctrl+S`), `Save Scene As...` (`Ctrl+Shift+S`), `Load Scene` y `New Scene`.
* Las escenas se guardan en JSON (`Assets/Scenes/*.scene`) como una **lista plana de GameObjects**: cada uno con su **UID** propio, el **UID de su padre**, sus componentes (rotación como cuaternión `[x, y, z, w]`) y las referencias (UID) a los recursos. Al cargar se reconstruye la jerarquía a partir de los UID. Las escenas del formato anterior (v1, anidado) se siguen pudiendo abrir.

### 📁 Ventana *Assets* y recursos

* Navegación por carpetas (árbol a la izquierda y vista de iconos o lista), filtros rápidos (*All Models*, *All Textures*, *All Scenes*...) y búsqueda.
* **Importar**: arrastra ficheros (`.fbx`, `.obj`, `.png`, `.tga`, `.dds`...) desde el explorador de Windows a la ventana del motor; se copian a la carpeta abierta en *Assets* y se compilan a `/Library`.
* **Borrar**: botón `Eliminar Asset` o clic derecho → `Eliminar Archivo`. Se borra el asset, su `.meta` y todos sus binarios de `/Library`.
* **Opciones de importado**: botón `Opciones de Importado` o clic derecho → `Opciones de Importado...`. Se guardan en el `.meta` y se usan al regenerar `/Library`:
  * **Texturas**: filtrado (lineal / nearest), mipmaps, wrapping (repeat / clamp) y flip X / flip Y.
  * **Modelos**: escala global, conversión de ejes (Z-Up ↔ Y-Up), ignorar cámaras, ignorar luces, importar texturas, flip UVs y normales.
* **Ventana *Resources***: lista los recursos cargados con su UID y el número de referencias vivas. Una malla o textura usada por varios GameObjects solo está una vez en memoria.
  * Para comprobarlo, arrastra `StreetEnvironment.fbx` varias veces a la escena: el número de recursos no cambia, solo sube la columna *Refs*. Con 10 copias de la calle el motor pasa de unos 175 MB a unos 210 MB de RAM, porque cada copia solo añade sus GameObjects y no vuelve a cargar mallas ni texturas.
  * El botón `Demo: 10 Cubos Compartidos` crea 10 cubos que comparten una sola malla.

---

## ✨ Funcionalidad adicional (fuera de los requisitos)

* **GameObjects Static**: solo los objetos *Static* entran en el Octree. Los dinámicos se comprueban uno a uno, así mover un objeto no obliga a reconstruir el árbol. Los objetos Static quedan bloqueados durante Play.
* **Step frame** y **copia de seguridad en disco** del estado de Play (`Library/Temp`), recuperable si el motor se cierra en mitad de la simulación.
* **Importación de cámaras**: si se desactiva *Ignorar Cámaras*, las cámaras del FBX se crean como GameObjects con componente `Camera` (FOV, near/far y orientación hacia su objetivo, como las cámaras con *target* de 3ds Max).
* **Formato `.cmodel` v2**: guarda la jerarquía de nodos con sus transformaciones, una textura por malla (multi-material) y el tipo de nodo. Los `.cmodel` antiguos (v1) se detectan y se recompilan solos.
* **Visualización de depuración configurable** (menú `Debug`): rayo de picking con punto de impacto, aristas del frustum, AABB/OBB, nodos del Octree coloreados por profundidad, frustum congelable para ver el culling desde fuera, y estadísticas (mallas dibujadas/descartadas, tests realizados, tiempo de culling y de picking).
* **Previsualización de cámaras de escena** y cambio rápido de cámara activa desde el viewport.
* **Exportación a DDS** de cualquier textura desde el Inspector.

---

## 📝 Comentarios para el profesor

* **Sin FBX en runtime**: Assimp y DevIL solo se usan al **importar** a `/Library`. Al cargar un modelo, ya sea arrastrándolo o al iniciar, siempre se lee el `.cmodel` compilado (`ModuleModelLoader::LoadModel` → `ModelImporter::Load`).
* **Formatos propios** (`src/Resources/`): `.cmesh` (vértices, normales, UVs e índices), `.ctex` (RGBA8 + opciones de muestreo) y `.cmodel` (manifiesto con mallas, texturas y jerarquía). Todos llevan cabecera con *magic* y versión.
* **`.meta` y `/Library`** (`ModuleResources`): cada asset tiene un UUID persistente en su `.meta`, y las sub-mallas de un modelo también. Al arrancar se comparan las marcas de tiempo y solo se recompila lo que ha cambiado.
* **Octree** (`src/Scene/Octree.*`): se subdivide por número máximo de objetos y profundidad máxima. Se usa para el frustum culling (`ModuleRender`) y para el picking (`ModuleScene::CastRay`, con test rayo-AABB y después rayo-triángulo Möller-Trumbore).
* **Cámara del editor**: es un GameObject propio (fuera de la escena) con `ComponentTransform` + `CameraComponent`; `ModuleCamera` solo traduce la entrada del usuario a ese transform.
* **StreetEnvironment**: el FBX original está en `Assets/StreetEnvironment/` junto con sus texturas. Las rutas de textura del FBX apuntan al equipo del autor, así que el importador busca cada textura por nombre junto al modelo.

---

## 🛠️ Compilación

### Requisitos
* **Visual Studio 2022** (o 2026) con *Desarrollo para escritorio con C++* (MSVC con C++20).
* **CMake** 3.21 o superior.
* **[vcpkg](https://github.com/microsoft/vcpkg)** con la variable de entorno **`VCPKG_ROOT`** apuntando a su carpeta. Las dependencias se instalan solas en modo manifiesto (`vcpkg.json`).

### CMake Presets
```powershell
cmake --preset vs2022
cmake --build --preset vs2022-release
```
La primera vez vcpkg descarga y compila todas las dependencias (Assimp, SDL3, DevIL...), lo que puede tardar entre 15 y 20 minutos. Después quedan en su caché y las siguientes compilaciones tardan un par de minutos.

Presets disponibles: `vs2022`, `vs2026` y `ninja` (configuración) y `vs2022-debug`, `vs2022-release`, `vs2026-debug`, `vs2026-release` y `ninja-release` (compilación). Visual Studio también los detecta al abrir la carpeta del repositorio.

El ejecutable queda en `build\<preset>\Release\CastorEngine.exe`. El motor usa la carpeta `Assets/` del directorio de trabajo (al depurar desde Visual Studio, la raíz del repositorio) o, si no existe, la que está junto al ejecutable.

### Build de entrega (zip)
El zip de la entrega **no se monta a mano**: lo genera CMake con el target `package_release`.
```powershell
cmake --preset vs2022
cmake --build --preset vs2022-package
```
Resultado: `dist/CastorEngine-v2.1.zip` (la versión se cambia con `-DCASTOR_VERSION=v2.2` al configurar). El target ([`cmake/PackageRelease.cmake`](cmake/PackageRelease.cmake)):
* Se niega a empaquetar si no es **Release**.
* Monta la estructura pedida: `Castor Engine vX.Y/` con `CastorEngine/` (`.exe`, DLLs y `Assets/`), `README.md`, `LICENCE.md` y `Licences/`.
* Copia **solo las DLLs que el ejecutable necesita** (recorre sus dependencias), nunca restos de la carpeta de compilación.
* No incluye `/Library` (se regenera al arrancar) ni `.pdb`, `.lib`, `.ini` o `.log`, y falla si el zip supera 200 MB.

En GitHub, el workflow [`.github/workflows/release.yml`](.github/workflows/release.yml) usa exactamente el mismo target y publica el zip en *Releases* (a mano desde la pestaña *Actions* o al subir un tag `v*`).

---

## 📚 Bibliotecas de terceros y licencias

Todas las bibliotecas externas se distribuyen bajo licencias de código abierto (detalladas en la carpeta [`Licences/`](Licences/)):

| Biblioteca | Versión | Propósito | Licencia | Enlace |
| :--- | :--- | :--- | :--- | :--- |
| **SDL3** | 3.2.x | Ventana, eventos, contexto OpenGL y entrada | zlib License | [libsdl.org](https://wiki.libsdl.org/SDL3) |
| **OpenGL / GLAD** | 4.6 Core | API gráfica y cargador de funciones OpenGL | MIT / Public Domain | [glad.dav1d.de](https://glad.dav1d.de/) |
| **Dear ImGui** | 1.91+ (Docking) | Interfaz del editor y ventanas acoplables | MIT License | [github.com/ocornut/imgui](https://github.com/ocornut/imgui) |
| **Assimp** | 6.0.x | Importación de modelos y jerarquías 3D | BSD 3-Clause | [assimp.org](https://www.assimp.org/) |
| **DevIL** | 1.8.x | Carga y conversión de imágenes | LGPL v2.1 | [openil.sourceforge.net](https://openil.sourceforge.net/) |
| **GLM** | 0.9.9.x | Álgebra lineal y transformaciones | Happy Bunny / MIT | [github.com/g-truc/glm](https://github.com/g-truc/glm) |
| **nlohmann/json** | 3.x | Serialización de escenas en JSON | MIT License | [github.com/nlohmann/json](https://github.com/nlohmann/json) |

Además, la build incluye las DLLs de las dependencias de Assimp (**zlib**, **minizip**, **kuba--/zip**, **poly2tri**, **pugixml**) y de DevIL (**libpng**, **libjpeg-turbo**, **LibTIFF**, **JasPer**, **Little CMS**, **liblzma**). Sus licencias también están en [`Licences/`](Licences/).

---

## 📄 Licencia del proyecto

Este proyecto está bajo la Licencia **MIT**. Consulta el archivo [`LICENCE.md`](LICENCE.md) para más detalles.

```text
MIT License
Copyright (c) 2026 Castor-Engine (Bruno Gómez, Víctor Pérez, Mario Torrents)
```
