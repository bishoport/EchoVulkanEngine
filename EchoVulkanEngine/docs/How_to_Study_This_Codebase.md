# Como estudiar este codigo paso a paso

Esta guia esta pensada para aprender `EchoVulkanEngine` sin leer el proyecto de
forma caotica.

La idea no es "entender todo Vulkan de golpe", sino recorrer el codigo en un
orden que tenga sentido y hacer pequenas comprobaciones en cada parada.

Si vienes de OpenGL, usa esta regla mental:

- primero entiende el flujo del frame
- luego entiende que objeto Vulkan hace cada parte de ese flujo
- despues toca el codigo con cambios pequenos y controlados

## 1. El mapa mental minimo

Antes de abrir archivos, memoriza esta cadena:

`main -> Application -> Window -> EngineDevice -> SwapChain -> Pipeline -> CommandBuffer -> Submit -> Present`

Ese es el camino real del programa.

Si te pierdes, vuelve siempre a esa cadena.

## 2. Orden de lectura recomendado

Lee en este orden:

1. `src/main.cpp`
2. `include/Application.h`
3. `src/Application.cpp`
4. `include/window.h`
5. `src/Window.cpp`
6. `include/engine_device.h`
7. `src/engine_device.cpp`
8. `include/SwapChain.h`
9. `src/SwapChain.cpp`
10. `include/Pipeline.h`
11. `src/Pipeline.cpp`
12. `shaders/09_shader_base.slang`
13. `docs/Vulkan_from_OpenGL.md`

No empieces por `engine_device.cpp` a pelo.
Si lo haces, veras muchos objetos Vulkan antes de saber para que los necesita el
programa.

## 3. Primera pasada: entender el flujo sin atascarte

En la primera lectura no intentes memorizar structs ni flags de Vulkan.
Solo responde:

- quien crea a quien
- en que orden
- que hace cada fase

### 3.1 `main.cpp`

Objetivo:

- ver que el punto de entrada solo crea `Application` y llama `Run()`

Pregunta de control:

- quien controla el ciclo completo del programa

Respuesta esperada:

- `Application`

### 3.2 `Application.h`

Objetivo:

- ver las piezas de alto nivel que posee el programa

Fijate en:

- `m_Window`
- `m_Device`
- `m_SwapChain`
- `m_Pipeline`
- `m_CommandBuffers`
- semaforos, fences e `m_ImagesInFlight`

Pregunta de control:

- que objetos forman el renderer minimo actual

### 3.3 `Application.cpp`

Esta es la pieza mas importante para empezar.

Objetivo:

- entender el flujo de inicializacion
- entender el flujo de `DrawFrame()`

Lee estas funciones en este orden:

1. `Run()`
2. `Init()`
3. `InitWindow()`
4. `InitVulkan()`
5. `CreateRenderResources()`
6. `DrawFrame()`
7. `RecordCommandBuffer()`
8. `SubmitCommandBuffer()`
9. `PresentImage()`

Pregunta de control:

- que hace exactamente "dibujar un frame" en este engine

Respuesta esperada:

1. esperar fence
2. adquirir imagen
3. esperar imagen si seguia en uso
4. grabar command buffer
5. submit
6. present

No sigas hasta poder explicar eso con tus palabras.

## 4. Segunda pasada: entender cada capa

Ahora ya sabes "que pasa". Toca entender "que hace cada objeto".

### 4.1 `Window`

Archivos:

- `include/window.h`
- `src/Window.cpp`

Objetivo:

- entender que GLFW aqui solo crea la ventana
- entender que la `surface` no es un contexto OpenGL

Pregunta de control:

- que diferencia hay entre la ventana y la `VkSurfaceKHR`

Respuesta corta:

- la ventana pertenece al sistema de ventanas
- la `surface` es el puente entre esa ventana y Vulkan para presentar imagenes

### 4.2 `EngineDevice`

Archivos:

- `include/engine_device.h`
- `src/engine_device.cpp`

Este archivo es el nucleo de Vulkan del proyecto.

Leelo en este orden:

1. `createInstance()`
2. `setupDebugMessenger()`
3. `createSurface()`
4. `pickPhysicalDevice()`
5. `isDeviceSuitable()`
6. `createLogicalDevice()`
7. `createCommandPool()`

Objetivos:

- diferenciar `Instance`, `PhysicalDevice` y `Device`
- entender las queue families
- entender por que se piden features de forma explicita

Pregunta de control:

- por que el engine consulta `dynamicRendering` y `extendedDynamicState`

Respuesta corta:

- porque la ruta activa del renderer depende de esas features y Vulkan no las da
  por supuestas

### 4.3 `SwapChain`

Archivos:

- `include/SwapChain.h`
- `src/SwapChain.cpp`

Objetivo:

- entender que la swapchain es la cola de imagenes para presentar

Fijate en:

- formato de superficie
- present mode
- extent
- image views

Pregunta de control:

- por que no renderizamos directamente sobre `VkImage` y creamos `ImageView`

Respuesta corta:

- porque la `ImageView` es la vista concreta del recurso que el pipeline de
  rendering usa despues

### 4.4 `Pipeline`

Archivos:

- `include/Pipeline.h`
- `src/Pipeline.cpp`

Objetivo:

- entender que ahora la pipeline usa un unico shader module Slang
- entender que `dynamic rendering` sustituye al `RenderPass` clasico

Fijate en:

- `shaderModulePath`
- `vertEntryPoint`
- `fragEntryPoint`
- `CreateShaderModule()`
- `PipelineRenderingCreateInfo`

Pregunta de control:

- por que se usa un solo archivo `09_shader_base.spv` con dos entry points

Respuesta corta:

- porque Slang compila vertex y fragment dentro del mismo modulo y la pipeline
  elige la funcion correcta por entry point

### 4.5 El shader Slang

Archivo:

- `shaders/09_shader_base.slang`

Objetivo:

- entender de donde salen la geometria y el color del triangulo

Fijate en:

- `positions`
- `colors`
- `vertMain`
- `fragMain`

Pregunta de control:

- por que no existe vertex buffer en este ejemplo

Respuesta corta:

- porque el vertex shader genera posiciones y color usando `SV_VertexID`

## 5. Tercera pasada: seguir el frame de principio a fin

Cuando ya sepas para que sirve cada clase, vuelve a `Application.cpp` y sigue un
solo frame.

Haz este recorrido:

1. `DrawFrame()`
2. `AcquireNextSwapChainImage()`
3. `RecordCommandBufferForImage()`
4. `RecordCommandBuffer()`
5. `TransitionSwapChainImageLayout()`
6. `SubmitCommandBuffer()`
7. `PresentImage()`

Aqui es donde mucha gente empieza de verdad a "ver Vulkan".

## 6. Como leer `RecordCommandBuffer()`

`RecordCommandBuffer()` es una funcion critica.

Leela como una historia:

1. empezar grabacion
2. preparar color de limpieza
3. elegir la imagen concreta de swapchain
4. transicionar su layout a `ColorAttachmentOptimal`
5. describir el attachment de color
6. fijar viewport y scissor
7. `beginRendering()`
8. bind de pipeline
9. `draw(3, 1, 0, 0)`
10. `endRendering()`
11. transicionar a `PresentSrcKHR`
12. terminar grabacion

Pregunta de control:

- por que hay una funcion `TransitionSwapChainImageLayout()`

Respuesta corta:

- porque en Vulkan el uso de una imagen y su sincronizacion deben declararse de
  forma explicita

## 7. Como entender `pipelineBarrier`

Si `pipelineBarrier` te parece raro, usa este modelo mental:

En OpenGL el driver escondia muchos cambios de uso de recursos.

En Vulkan, la barrera dice:

- como se estaba usando el recurso antes
- como se va a usar ahora
- en que etapas de pipeline importa ese cambio

En este proyecto la imagen pasa por estos usos:

1. `Undefined` o estado previo
2. `ColorAttachmentOptimal`
3. `PresentSrcKHR`

No hace "trabajo visual".
Hace que el trabajo visual sea correcto y sincronizado.

## 8. Como entender la sincronizacion

No intentes memorizar nombres al principio.
Piensa en las preguntas que resuelven:

### 8.1 `m_ImageAvailableSemaphores`

Pregunta:

- la imagen ya esta disponible para que la GPU renderice sobre ella

### 8.2 `m_RenderFinishedSemaphores`

Pregunta:

- la GPU ya ha terminado de renderizar y se puede presentar

### 8.3 `m_InFlightFences`

Pregunta:

- la CPU ya puede reutilizar este slot de frame

### 8.4 `m_ImagesInFlight`

Pregunta:

- esta imagen concreta de swapchain aun esta asociada a trabajo pendiente

Si entiendes esas cuatro preguntas, ya entiendes mas de sincronizacion que mucha
gente al principio.

## 9. Plan de estudio en 5 sesiones

### Sesion 1

Lee:

- `main.cpp`
- `Application.h`
- `Application.cpp`

Objetivo:

- poder explicar el ciclo de vida completo del programa

### Sesion 2

Lee:

- `window.h`
- `Window.cpp`
- `engine_device.h`
- `engine_device.cpp`

Objetivo:

- poder explicar `Instance`, `Surface`, `PhysicalDevice`, `Device` y queues

### Sesion 3

Lee:

- `SwapChain.h`
- `SwapChain.cpp`

Objetivo:

- poder explicar que es la swapchain y por que existen las image views

### Sesion 4

Lee:

- `Pipeline.h`
- `Pipeline.cpp`
- `09_shader_base.slang`

Objetivo:

- poder explicar shader module, entry points y dynamic rendering

### Sesion 5

Vuelve a:

- `RecordCommandBuffer()`
- `DrawFrame()`
- `SubmitCommandBuffer()`
- `PresentImage()`

Objetivo:

- poder seguir un frame completo sin mirar notas

## 10. Ejercicios pequenos para aprender de verdad

Haz solo un cambio cada vez.

### Ejercicio 1

Cambia el color del fondo en `Application.cpp`.

Aprendes:

- donde se limpia el attachment
- donde vive el clear color

### Ejercicio 2

Cambia los colores del triangulo en `09_shader_base.slang`.

Aprendes:

- que parte de la imagen viene del shader y que parte del pass de render

### Ejercicio 3

Cambia las posiciones del triangulo en `09_shader_base.slang`.

Aprendes:

- que no hay vertex buffer y todo depende del shader

### Ejercicio 4

Cambia `cullMode` o `frontFace` en `Pipeline.cpp`.

Aprendes:

- que parte del estado grafico vive dentro de la pipeline

### Ejercicio 5

Cambia `ChooseSwapPresentMode()` en `SwapChain.cpp`.

Aprendes:

- que presentar no es solo "dibujar"; tambien hay politica de presentacion

## 11. Lo que aun no debes estudiar primero

No empieces ahora por:

- `RenderPass`
- `Framebuffers`
- tecnicas de memoria avanzadas
- descriptor sets complejos
- texturas
- depth buffer

No porque no importen, sino porque ahora mismo no forman el camino principal que
usa el renderer.

## 12. Senales de que ya lo estas entendiendo

Sabes que vas bien cuando puedes responder sin mirar:

- quien crea la `Surface`
- quien elige la GPU
- quien crea la `SwapChain`
- quien crea la `Pipeline`
- quien graba el `CommandBuffer`
- donde ocurre el `draw`
- donde se hace el submit
- donde se presenta la imagen
- por que existe `pipelineBarrier`

## 13. Resumen final

Tu objetivo inmediato no es dominar Vulkan entero.
Tu objetivo es poder contar la historia de este frame:

1. crear ventana
2. crear contexto Vulkan explicito
3. crear swapchain
4. crear pipeline
5. adquirir imagen
6. grabar command buffer
7. transicionar layout
8. renderizar
9. submit
10. presentar

Si puedes contar esa historia mirando este proyecto, ya has dejado de "seguir un
tutorial" y has empezado a entender Vulkan.
