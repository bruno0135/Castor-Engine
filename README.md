# Castor Engine

[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![OpenGL](https://img.shields.io/badge/OpenGL-4.6%20Core-orange.svg)](https://www.khronos.org/opengl/)
[![SDL3](https://img.shields.io/badge/SDL-3.x-red.svg)](https://wiki.libsdl.org/SDL3)
[![Dear ImGui](https://img.shields.io/badge/Dear%20ImGui-1.91%20Docking-purple.svg)](https://github.com/ocornut/imgui)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENCE.md)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-lightgrey.svg)]()

**Castor Engine** es un motor de videojuegos 3D desarrollado en **C++20** con una arquitectura modular por componentes (ECS-lite y Scene Graph), pipeline de renderizado moderno en **OpenGL 4.6 Core**, gestión de ventanas y eventos con **SDL3**, importación de modelos mediante **Assimp**, procesamiento de texturas con **DevIL**, matemáticas con **GLM** y una interfaz de usuario profesional basada en **Dear ImGui (Docking)**.

---

## 👥 Miembros del Equipo

* **Bruno Gómez**: [https://github.com/bruno0135](https://github.com/bruno0135)
* **Víctor Pérez**: [https://github.com/victorpeor](https://github.com/victorpeor)
* **Mario Torrents**: [https://github.com/MarioTorrentsRodriguez](https://github.com/MarioTorrentsRodriguez)

**Repositorio del Proyecto**: [https://github.com/bruno0135/Castor-Engine](https://github.com/bruno0135/Castor-Engine)

---

## 🚀 Características Principales

### 1. Arquitectura Modular y Scene Graph (ECS-lite)
* **Módulo de Escena (`ModuleScene`)**: Módulo dedicado a la gestión integral del Scene Graph, ciclo de vida de los GameObjects, búsqueda, selección y operaciones diferidas de re-emparentado y destrucción.
* **Bucle Principal Modular**: Implementación de la clase `Application` que orquesta la ejecución jerárquica de subsistemas (`ModuleWindow`, `ModuleInput`, `ModuleCamera`, `ModuleScene`, `ModuleEditor`, `ModuleModelLoader`, `ModuleRender`) con ciclo de vida estricto (`Init()`, `PreUpdate()`, `Update()`, `PostUpdate()`, `CleanUp()`).
* **Jerarquía de Escena (Scene Graph)**: Estructura en árbol de `GameObject` con relaciones padre-hijo, permitiendo transformaciones compuestas y propagación de matrices globales en cascada. Al cambiar de padre o desvincular un objeto, **se recalcula automáticamente la matriz local para preservar la posición, rotación y escala globales en el espacio 3D**.
* **Sistema de Componentes**:
  * **`ComponentTransform`**: Posición, rotación (Euler) y escala locales/globales con cálculo matricial optimizado mediante **GLM**.
  * **`ComponentMesh`**: Administración de buffers de GPU (VAO, VBO, EBO), conteo de geometrías (vértices, caras, índices), visualizador de normales y opción de eliminación directa desde el Inspector.
  * **`ComponentTexture`**: Gestión de texturas difusas asignadas, dimensiones, canales, ID de GPU, alternancia con textura damero, carga manual de archivos y opción de eliminación directa desde el Inspector.

### 2. Pipeline de Renderizado Moderno (OpenGL 4.6 Core)
* **Contexto OpenGL 4.6 Core**: Inicialización a través de SDL3 con doble búfer, depth buffer de 24 bits y stencil buffer de 8 bits.
* **Gestión de Depth Test**: Activación automática del `GL_DEPTH_TEST` en el render pass 3D según los requerimientos de la pasada de dibujado.
* **Off-Screen Rendering (Framebuffer Object - FBO)**: Renderizado completo de la escena 3D a una textura acoplada dinámicamente en el viewport de ImGui, adaptando el aspect ratio y la resolución en tiempo real sin distorsión.
* **Shaders GLSL Modernos**: Compilación en tiempo de ejecución, linkado y comprobación de errores para shaders `#version 460 core` con transferencia de matrices uniform (`model_matrix`, `view`, `projection`).
* **Primitivas Paramétricas 3D**:
  * Cubo indexado (8 vértices únicos, 36 índices).
  * Cubo por arrays (36 vértices independientes).
  * Esfera UV (anillos y sectores configurables).
  * Cilindro con tapas circulares y laterales continuos.
  * Pirámide de base cuadrangular.

### 3. Carga e Importación de Activos (Assimp & DevIL)
* **Carga Universal de Modelos 3D**: Procesamiento de archivos `.fbx`, `.obj`, `.dae`, `.blend`, `.3ds`, `.ply`, `.stl`, `.gltf`, `.glb` mediante **Assimp**, reconstruyendo la jerarquía de nodos en GameObjects independientes y resolviendo las rutas de texturas directamente a partir de la información del material sin fallbacks arbitrarios.
* **Carga de Texturas**: Decodificación multiformato (`.png`, `.dds`, `.jpg`, `.jpeg`, `.tga`, `.bmp`) mediante **DevIL** con asignación automática de parámetros de filtrado y envoltura (`GL_REPEAT`, `GL_LINEAR_MIPMAP_LINEAR`).
* **Soporte Drag & Drop**:
  * Arrastre de archivos 3D (`.fbx`, `.obj`, etc.) para instanciarlos en la escena.
  * Arrastre de texturas (`.png`, `.jpg`, etc.) asignándolas directamente al **GameObject seleccionado** en el Inspector y a sus mallas descendientes.

### 4. Editor Integrado con Dear ImGui (Docking)
* **Entorno Multiventana Dockable**: Espacio de trabajo personalizable y desacoplable.
* **Scene Viewport**: Visualización de la escena interactiva con detección de foco/hover.
* **Hierarchy Panel**: Árbol de la escena con filtrado de búsqueda en tiempo real, selección de nodos, adición y eliminación de entidades. Soporte para re-emparentado por Drag & Drop diferido seguro (sin errores de iteración en ImGui) y opción de desvincular a la raíz de la escena.
* **Inspector Panel**: Inspección y edición de componentes `Transform`, `Mesh` y `Texture` con posibilidad de **añadir y borrar componentes**, así como cargar o cambiar texturas interactivamente.
* **Configuration Panel**: Modificación de parámetros de render (Cull Face, Wireframe, VSync), ajustes de ventana, monitor de entrada y perfilado de rendimiento. Encapsulación limpia con getters/setters para información del controlador gráfico.
* **Console Panel**: Salida en tiempo real de los logs del motor con filtrado y auto-scroll.
* **Ventana About**: Información del proyecto, enlaces a miembros, licencias y versiones de dependencias.

---

## 🎮 Guía de Controles

### 🕹️ Controles de Cámara (Estilo Unity)

La navegación en el espacio 3D se realiza interactuando sobre la ventana **Scene Viewport**:

| Acción | Control | Descripción |
| :--- | :--- | :--- |
| **Vuelo Libre (Free Look / FPS)** | **Clic Derecho (mantener) + Mover Ratón** | Rota la orientación de la cámara en primera persona (Yaw / Pitch). |
| **Movimiento en Vuelo 3D** | **Clic Derecho + WASD** | Desplaza la cámara en el espacio 3D (W: adelante, S: atrás, A: izquierda, D: derecha). |
| **Elevación Vertical** | **Clic Derecho + E / Q** | Eleva (`E`) o desciende (`Q`) la cámara sobre el eje global vertical. |
| **Aceleración (Sprint)** | **SHIFT (mantener) + WASD** | Duplica la velocidad de traslación de la cámara durante el vuelo libre. |
| **Orbitar Cámara** | **Alt + Clic Izquierdo (mantener) + Arrastrar** | Orbita la cámara alrededor del punto objetivo o del `GameObject` seleccionado. |
| **Desplazamiento / Paneo (Pan)** | **Botón Central del Ratón (mantener) + Arrastrar** | Mueve lateral y verticalmente la cámara y su foco en el plano de la vista. |
| **Zoom** | **Rueda del Ratón** | Acerca o aleja la cámara del punto focal. |
| **Enfoque Suave (Focus)** | **Tecla `F`** | Enfoca el `GameObject` seleccionado (o el modelo completo) con animación suave (*SmoothStep*). |
| **Resetear Cámara** | **Menú `Camera` $\rightarrow$ `Reset Camera`** | Restablece la posición y orientación por defecto de la cámara. |

---

### 🖥️ Interacción con el Editor y Menús

* **Arrastrar y Soltar (Drag & Drop)**:
  * Arrastra cualquier archivo 3D compatible (`.fbx`, `.obj`, etc.) sobre la ventana para cargarlo en la escena.
  * Selecciona un objeto en la jerarquía y arrastra un archivo de textura (`.png`, `.dds`, etc.) sobre la ventana para asignárselo instantáneamente.
* **Panel Hierarchy**:
  * Haz clic en cualquier objeto para seleccionarlo e inspeccionar sus propiedades.
  * Arrastra un objeto sobre otro para re-emparentarlo (se preserva la transformación global).
  * Arrastra un objeto al fondo de la jerarquía o usa el menú contextual `Detach to Scene Root` para desvincularlo.
* **Panel Inspector**:
  * Modifica `Position`, `Rotation` y `Scale`.
  * **Borrar Componentes**: Puedes pulsar los botones dedicados para borrar `ComponentMesh` o `ComponentTexture`.
  * **Cargar Textura**: Introduce una ruta local o haz drag & drop para asignar una textura al objeto.

---

## 🛠️ Compilación y Ejecución

### Requisitos del Sistema
* **Compilador**: Microsoft Visual C++ (MSVC), GCC o Clang con soporte completo para C++20.
* **CMake**: Versión 3.22 o superior.
* **Gestor de paquetes**: [vcpkg](https://github.com/microsoft/vcpkg) (se utiliza en modo manifiesto con `vcpkg.json`).

### Método 1: Estándar con CMake y vcpkg (Multiplataforma)
Puedes compilar directamente desde terminal usando CMake sin depender de scripts propietarios:

```bash
# 1. Configurar el proyecto (vcpkg resolverá automáticamente las dependencias del vcpkg.json)
cmake -B build -S .

# 2. Compilar en modo Release
cmake --build build --config Release
```

Si tienes `vcpkg` en una ruta personalizada, pasa la toolchain:
```bash
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE="/ruta/a/vcpkg/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release
```

### Método 2: Script Automatizado para Windows (`build.bat`)
Para mayor comodidad en entornos Windows, se proporciona un script batch:
```bat
.\build.bat
```
El ejecutable resultante se ubicará en `build\Release\CastorEngine.exe`.

---

## 📚 Bibliotecas de Terceros y Licencias

Todas las bibliotecas externas utilizadas se distribuyen bajo licencias permisivas de código abierto (detalladas en el directorio [`Licences/`](Licences/)):

| Biblioteca | Versión | Propósito | Licencia | Enlace |
| :--- | :--- | :--- | :--- | :--- |
| **SDL3** | 3.2.x | Gestión de ventanas, eventos, contexto OpenGL y entrada | zlib License | [libsdl.org](https://wiki.libsdl.org/SDL3) |
| **OpenGL / GLAD** | 4.6 Core | API gráfica moderna y gestor de funciones OpenGL | MIT / Public Domain | [glad.dav1d.de](https://glad.dav1d.de/) |
| **Dear ImGui** | 1.91+ (Docking) | Interfaz gráfica y sistema de ventanas desacoplables | MIT License | [github.com/ocornut/imgui](https://github.com/ocornut/imgui) |
| **Assimp** | 5.4.x | Importación y procesado de jerarquías y modelos 3D | BSD 3-Clause | [assimp.org](https://www.assimp.org/) |
| **DevIL** | 1.8.x | Carga y descompresión de formatos de imagen | LGPL v2.1 | [openil.sourceforge.net](https://openil.sourceforge.net/) |
| **GLM** | 0.9.9.x | Álgebra lineal, transformaciones y operaciones matemáticas | Happy Bunny / MIT | [github.com/g-truc/glm](https://github.com/g-truc/glm) |

---

## 📄 Licencia del Proyecto

Este proyecto está bajo la Licencia **MIT**. Consulta el archivo [`LICENCE.md`](LICENCE.md) para más detalles.

```text
MIT License
Copyright (c) 2026 Castor-Engine (Bruno Gómez, Víctor Pérez, Mario Torrents)
```
