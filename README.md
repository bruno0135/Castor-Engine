# Castor Engine

Castor Engine es un motor de videojuegos en C++20 con arquitectura modular (Application / Modules), renderizado moderno en **OpenGL 4.6 Core**, **SDL3**, gestor de paquetes **vcpkg**, biblioteca matemática **GLM** y editor integrado con **Dear ImGui (Docking)**.

## Características

- **Ventana y Contexto Moderno**: Inicialización de ventana y contexto OpenGL 4.6 Core mediante **SDL3** con doble búfer, depth buffer de 24 bits y stencil de 8 bits.
- **Detección de Driver y GPU**: Lectura y logging en tiempo real de `GL_VENDOR`, `GL_RENDERER`, `GL_VERSION` y `GL_SHADING_LANGUAGE_VERSION`.
- **Pipeline de Shaders GLSL Moderno**: Compilación, enlazado y control de errores para shaders GLSL (`#version 460 core`) con paso de matrices Uniform (`model_matrix`, `view`, `projection`).
- **Renderizado Directo y por Índices**: Soporte para `glDrawArrays` y `glDrawElements` mediante VAO, VBO y EBO con 8 vértices únicos para el cubo.
- **Librería de Geometría Básica (3D Primitives)**:
  - **Cubo (Indexado)** (8 vértices únicos, 36 índices)
  - **Cubo (Arrays)** (36 vértices con caras de colores independientes)
  - **Esfera (UV Sphere)** (generación paramétrica por anillos y sectores)
  - **Pirámide** (base cuadrada y caras triangulares)
  - **Cilindro** (caras laterales continuas y tapas circulares superior/inferior)
- **Cámara 3D Interactiva (GLM)**: Proyección en perspectiva y matriz de vista con controles de órbita (clic izquierdo), paneo (clic derecho) y zoom (rueda de desplazamiento).
- **Editor Dear ImGui con Docking**:
  - **Scene Viewport (Bonus FBO)**: Renderizado off-screen a un Framebuffer Object (FBO) proyectado en la ventana de ImGui con redimensionado dinámico y ajuste de aspect ratio.
  - **OpenGL & Render Settings**: Toggles para `GL_DEPTH_TEST`, `GL_CULL_FACE` (Front/Back) y Wireframe Mode (`glPolygonMode`).
  - **Hardware & Driver Info**: Monitor de GPU, versión de GL/GLSL, FPS y tiempos de frame.
  - **Primitive & Transform Inspector**: Selección de forma 3D, posición, rotación, escala y opción de auto-rotación.
  - **Consola de Logs**: Registro en tiempo real de eventos del motor.

## Dependencias (gestionadas vía vcpkg)

- `fmt`
- `sdl3`
- `glad` (loader con especificación OpenGL 4.6 Core)
- `glm`
- `imgui` (con soporte `docking-experimental`, `opengl3-binding` y `sdl3-binding`)

## Compilación y Ejecución

### Desde la línea de comandos (PowerShell con CMake):
```powershell
cmake --preset=default
cmake --build build --config Release
.\build\Release\CastorEngine.exe
```

### Desde Visual Studio 2022:
1. Abrir la carpeta del proyecto en Visual Studio 2022 (`Open Folder`).
2. Visual Studio detectará automáticamente el archivo `CMakeLists.txt` y `vcpkg.json`.
3. Seleccionar la configuración `Release` o `Debug` con el proyecto de inicio `CastorEngine.exe`.
4. Compilar y ejecutar (F5 / Ctrl+F5).
