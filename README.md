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
* **Bucle Principal Modular**: Implementación de la clase `Application` que orquesta la ejecución jerárquica de subsistemas (`ModuleWindow`, `ModuleInput`, `ModuleCamera`, `ModuleEditor`, `ModuleModelLoader`, `ModuleRender`) con ciclo de vida estricto (`Init()`, `PreUpdate()`, `Update()`, `PostUpdate()`, `CleanUp()`).
* **Jerarquía de Escena (Scene Graph)**: Estructura en árbol de `GameObject` con relaciones padre-hijo, permitiendo transformaciones compuestas y propagación de matrices globales en cascada.
* **Sistema de Componentes**:
  * **`ComponentTransform`**: Posición, rotación (Euler) y escala locales/globales con cálculo matricial optimizado mediante **GLM**.
  * **`ComponentMesh`**: Administración de buffers de GPU (VAO, VBO, EBO), conteo de geometrías (vértices, caras, índices) y enlace con el visualizador de normales.
  * **`ComponentTexture`**: Gestión de texturas difusas asignadas, dimensiones, canales, ID de GPU y alternancia con textura damero.

### 2. Pipeline de Renderizado Moderno (OpenGL 4.6 Core)
* **Contexto OpenGL 4.6 Core**: Inicialización a través de SDL3 con doble búfer, depth buffer de 24 bits y stencil buffer de 8 bits.
* **Off-Screen Rendering (Framebuffer Object - FBO)**: Renderizado completo de la escena 3D a una textura acoplada dinámicamente en el viewport de ImGui, adaptando el aspect ratio y la resolución en tiempo real sin distorsión.
* **Shaders GLSL Modernos**: Compilación en tiempo de ejecución, linkado y comprobación de errores para shaders `#version 460 core` con transferencia de matrices uniform (`model_matrix`, `view`, `projection`).
* **Primitivas Paramétricas 3D**:
  * Cubo indexado (8 vértices únicos, 36 índices).
  * Cubo por arrays (36 vértices independientes).
  * Esfera UV (anillos y sectores configurables).
  * Cilindro con tapas circulares y laterales continuos.
  * Pirámide de base cuadrangular.

### 3. Carga e Importación de Activos (Assimp & DevIL)
* **Carga Universal de Modelos 3D**: Procesamiento de archivos `.fbx`, `.obj`, `.dae`, `.blend`, `.3ds`, `.ply`, `.stl`, `.gltf`, `.glb` mediante **Assimp**, reconstruyendo la jerarquía de nodos en GameObjects independientes.
* **Carga de Texturas**: Decodificación multiformato (`.png`, `.dds`, `.jpg`, `.jpeg`, `.tga`, `.bmp`) mediante **DevIL** con asignación automática de parámetros de filtrado y envoltura (`GL_REPEAT`, `GL_LINEAR_MIPMAP_LINEAR`).
* **Soporte Drag & Drop**: Arrastre de archivos directamente desde el explorador del sistema a la ventana para instanciar modelos o asignar texturas instantáneamente.

### 4. Editor Integrado con Dear ImGui (Docking)
* **Entorno Multiventana Dockable**: Espacio de trabajo personalizable y desacoplable.
* **Scene Viewport**: Visualización de la escena interactiva con detección de foco/hover.
* **Hierarchy Panel**: Árbol de la escena con filtrado de búsqueda en tiempo real, selección de nodos, adición y eliminación de entidades.
* **Inspector Panel**: Inspección y edición de componentes `Transform`, `Mesh` (con estadísticas) y `Texture` (con previsualización e información de archivo).
* **Configuration Panel**: Modificación de parámetros de render (Depth Test, Cull Face, Wireframe, VSync), ajustes de ventana, monitor de entrada y perfilado de rendimiento.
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
  * Arrastra un archivo de textura (`.png`, `.dds`, etc.) sobre la ventana para asignarlo al objeto o modelo activo.
* **Barra de Menús Superior**:
  * **`File`**: Permite cerrar la aplicación (`Alt+F4`).
  * **`View`**: Activa o desactiva paneles individuales (`Viewport`, `Console`, `Hierarchy`, `Inspector`, `Configuration`) y permite restablecer la distribución inicial (**`Reset Layout`**).
  * **`GameObject`**:
    * `Create Empty`: Crea un objeto vacío en la escena (o como hijo del seleccionado).
    * `3D Object`: Crea primitivas directamente en la escena (`Cube`, `Sphere`, `Cylinder`, `Pyramid`).
  * **`Camera`**: Opciones de centrado de vista y reseteo.
  * **`Help`**: Enlaces directos al repositorio, reporte de incidencias, descargas y cuadro de diálogo `About Castor Engine`.
* **Panel Hierarchy**:
  * Haz clic en cualquier objeto para seleccionarlo e inspeccionar sus propiedades.
  * Usa la barra de búsqueda para filtrar objetos por nombre.
  * Pulsa el botón `🗑` o usa la tecla `Supr` para eliminar el objeto seleccionado.
* **Panel Inspector**:
  * Ajusta la posición, rotación y escala de forma interactiva con los campos deslizables (*drag sliders*).
  * Activa la visualización de normales de vértices o de caras.
  * Alterna entre la textura difusa original y la textura damero (*checkerboard*).

---

## ✨ Extras y Mejoras Implementadas

1. **Visualizador de Normales Avanzado (`NormalVisualizer`)**:
   * Generación dinámica de líneas de depuración en GPU (`GL_LINES`) con shader optimizado específico.
   * **Normales de Vértice**: Representadas en color magenta desde cada vértice en la dirección de su normal.
   * **Normales de Cara**: Representadas en color cian desde el baricentro de cada triángulo.
   * Control dinámico de longitud de línea y activación independiente desde el Inspector o la Configuración.
2. **Sistema Drag & Drop Universal**:
   * Detección automática por extensión sin bloquear el hilo principal.
   * Soporte simultáneo para mallas geométricas y mapas de textura.
3. **Generador Procedural de Textura Damero (Checkerboard)**:
   * Generación algorítmica de un patrón ajedrezado de $64 \times 64$ píxeles sin necesidad de ficheros externos.
   * Permite verificar el mapeado de coordenadas UV de cualquier modelo inmediatamente.
4. **Enfoque Suave de Cámara con Bounding Box Dinámico**:
   * Al pulsar la tecla `F`, el motor calcula automáticamente la caja englobante (AABB) de la jerarquía seleccionada y deduce la distancia óptima en base al campo de visión (FOV).
   * La transición utiliza una función cúbica *SmoothStep* ($3t^2 - 2t^3$) para lograr un desplazamiento fluido sin saltos de cámara.
5. **Monitor de Rendimiento en Tiempo Real**:
   * Gráficas históricas de los últimos 120 fotogramas tanto para **FPS** como para **Tiempo por Frame (ms)**.
   * Selección entre modo **Histograma** y modo **Líneas**.
   * Cálculo en vivo de valores mínimo, máximo y media.
6. **Inspección de Hardware y Recursos del Sistema**:
   * Lectura de información de la GPU (`GL_VENDOR`, `GL_RENDERER`, `GL_VERSION`, `GL_SHADING_LANGUAGE_VERSION`).
   * Lectura de memoria RAM del proceso y memoria total del sistema (`GetProcessMemoryInfo`).
   * Detección de núcleos de CPU lógicos.
   * Detección de memoria VRAM dedicada y disponible mediante extensiones `NVX_gpu_memory_info` o `ATI_meminfo`.
7. **Estilo Visual e Integración High-DPI**:
   * Carga de fuentes vectoriales del sistema (*Segoe UI* a 17px) con oversampling subpíxel.
   * Paleta oscura profesional (*Dark Slate Theme*) con bordes redondeados, contraste mejorado y distribución persistente.

---

## 👨‍🏫 Notas para el Profesor

Esta sección resume las indicaciones para facilitar la corrección y evaluación del proyecto:

### 1. Activos Incluidos para Prueba
En la carpeta [`Assets/`](Assets/) se proporcionan diversos modelos y texturas para evaluar todas las capacidades del motor:
* **`BakerHouse.fbx` & `Baker_house.png`**: Modelo de referencia de la práctica, cargado automáticamente al arrancar la aplicación si se encuentra en la ruta de trabajo.
* **`Pixel_Pistol.fbx` & `T_MK23.png`**: Modelo de prueba adicional con jerarquía de nodos.
* **`pixel_vityaz_release.fbx` & `T_Wep_Vityaz_D.png`**: Modelo con geometría compleja.
* **`test_cube.obj`**: Modelo ligero para validación rápida de carga en formato OBJ.

### 2. Guía Rápida de Verificación de Criterios

1. **Carga Automática**:
   * Al iniciar el motor, `BakerHouse.fbx` se carga automáticamente con su jerarquía de nodos, malla y textura correspondiente (`Baker_house.png`).
2. **Prueba de Drag & Drop**:
   * Arrastrar cualquier archivo desde la carpeta `Assets/` (por ejemplo `Pixel_Pistol.fbx`) y soltarlo dentro de la ventana de la aplicación. Se creará la jerarquía en el árbol de escena y se visualizará en el viewport.
   * Arrastrar a continuación una textura (`.png`) para comprobar su sustitución en tiempo real.
3. **Controles de Cámara y Tecla 'F'**:
   * Seleccionar cualquier nodo en la jerarquía y pulsar la tecla **`F`**: la cámara realizará una transición suave hacia el centro geométrico del objeto ajustando la distancia según su tamaño.
   * Mantener el **clic derecho** y desplazarse con **WASD** + **Q/E** y **SHIFT** para comprobar el vuelo 3D.
   * Probar **Alt + Clic Izquierdo** para orbitar alrededor del objeto seleccionado.
4. **Inspección de Jerarquía y Componentes**:
   * En la ventana **Hierarchy**, expandir los nodos para verificar que la estructura de la escena refleja con fidelidad los nodos del archivo original.
   * En el **Inspector**, comprobar la visualización de los componentes `Transform`, `Mesh` (con conteo de vértices, caras e índices) y `Texture`.
   * En el componente `Texture`, alternar la casilla **"Textura Damero (Checkerboard)"** para verificar las coordenadas UV.
5. **Visualización de Normales**:
   * En el **Inspector** (o en la pestaña *Renderer* de la ventana *Configuration*), marcar las casillas **"Normales de Vértice"** y **"Normales de Cara"**. Ajustar el control deslizante de longitud de normales para apreciar su orientación en el espacio.
6. **Ventana Configuration y Hardware**:
   * Abrir la pestaña **Renderer** para conmutar `Depth Test`, `Cull Face`, `Wireframe` y `VSync`.
   * Inspeccionar la sección **Información del Sistema** para revisar los datos de CPU, RAM, GPU y VRAM.
   * Comprobar la gráfica de rendimiento interactiva (Histograma vs Líneas).
7. **Ventana About**:
   * Acceder a `Help -> About Castor Engine...` para verificar los enlaces a los repositorios de los miembros del equipo, las licencias y la versión de las bibliotecas utilizadas.

---

## 🛠️ Compilación y Ejecución

### Requisitos del Sistema
* **Sistema Operativo**: Windows 10/11 (x64).
* **Compilador**: Microsoft Visual C++ (MSVC) con soporte completo para C++20 (Visual Studio 2022 v17.0+).
* **CMake**: Versión 3.22 o superior.

### Método 1: Script Automatizado (`build.bat`)
El proyecto incluye un script que localiza automáticamente CMake y el compilador de Visual Studio, configura las dependencias y compila en modo Release:
```bat
.\build.bat
```
El ejecutable resultante se ubicará en `build\Release\CastorEngine.exe`.

### Método 2: CMake por Línea de Comandos
```powershell
# 1. Configurar el proyecto
cmake -B build -S . -A x64

# 2. Compilar en configuración Release
cmake --build build --config Release

# 3. Ejecutar
.\build\Release\CastorEngine.exe
```

### Método 3: Visual Studio 2022
1. Abrir Visual Studio 2022 y seleccionar **"Abrir una carpeta local"** (*Open Folder*), seleccionando la raíz del repositorio.
2. Visual Studio detectará automáticamente el archivo [`CMakeLists.txt`](CMakeLists.txt) y el manifiesto [`vcpkg.json`](vcpkg.json).
3. Seleccionar el destino de inicio `CastorEngine.exe` y la configuración deseada (`Release` recomendada).
4. Compilar y ejecutar mediante `F5` o `Ctrl + F5`.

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
| **fmt** | 10.x | Formateo eficiente y seguro de cadenas de texto | MIT License | [fmt.dev](https://fmt.dev/) |

---

## 📄 Licencia del Proyecto

Este proyecto está bajo la Licencia **MIT**. Consulta el archivo [`LICENCE.md`](LICENCE.md) para más detalles.

```text
MIT License
Copyright (c) 2026 Castor-Engine (Bruno Gómez, Víctor Pérez, Mario Torrents)
```
