# Vulkan desde OpenGL en este proyecto

Esta guia esta pensada para leer `EchoVulkanEngine` viniendo de OpenGL y entender
la estructura real que usa hoy el proyecto.

No intenta explicar toda Vulkan. El objetivo es ayudarte a responder estas
preguntas:

- que objeto hace que cosa
- por que hay tantas piezas para dibujar un triangulo
- que partes del flujo sustituyen a la "magia" que el driver hacia en OpenGL
- como encaja `dynamic rendering` y por que ya no usamos `RenderPass` clasico

El engine actual:

- usa Vulkan 1.3
- usa `vk::raii`
- usa `dynamic rendering`
- usa un shader Slang unico con dos entry points
- no usa vertex buffers, index buffers, descriptor sets ni depth buffer

## 1. La diferencia mental mas importante

En OpenGL trabajabas sobre un contexto global y mucho estado implicito:

- `glUseProgram`
- `glBindBuffer`
- `glBindFramebuffer`
- `glViewport`
- `glDrawArrays`

La GPU "recordaba" el estado actual y la draw call lo consumia.

En Vulkan el modelo mental es otro:

- casi todo es un objeto explicito
- describes capacidad y recursos por adelantado
- grabas trabajo en `command buffers`
- envias ese trabajo a una `queue`
- sincronizas CPU, GPU y presentacion tu mismo

OpenGL tiende a ser "cambia estado y dibuja".
Vulkan tiende a ser "crea infraestructura, graba comandos, sincroniza y presenta".

## 2. Que dibuja exactamente este ejemplo

Este proyecto dibuja un triangulo RGB sobre un fondo oscuro.

Detalles importantes:

- no hay `vertex buffer`
- no hay `index buffer`
- no hay `uniform buffer`
- no hay `descriptor set`
- no hay `depth attachment`

La geometria y el color salen del shader Slang:

- el vertex shader usa `SV_VertexID`
- genera tres posiciones
- asigna un color distinto a cada vertice
- el fragment shader recibe ese color y lo devuelve

Eso deja visible el esqueleto de Vulkan sin ruido extra.

## 3. Vista de alto nivel del engine actual

La ruta activa del proyecto es esta:

1. `main.cpp` crea `Application`
2. `Application` crea `Window`
3. `Application` crea `EngineDevice`
4. `Application` crea `SwapChain`
5. `Application` crea `Pipeline`
6. `Application` reserva `CommandBuffers`
7. `Application` crea semaforos y fences
8. en cada frame:
   - adquiere una imagen de swapchain
   - regraba su command buffer
   - hace submit
   - presenta

Importante:

- `RenderPass` y `Framebuffers` siguen existiendo en el repo como codigo antiguo
- pero ya no forman parte del flujo principal del renderer
- la ruta activa usa `dynamic rendering`

## 4. `main.cpp`: el punto de entrada

`main.cpp` solo crea `Application` y llama a `Run()`.

Si vienes de OpenGL, piensa en esto como el antiguo sitio donde hacias:

- crear ventana
- inicializar GL
- cargar shaders
- entrar en el loop principal

Ahora todo eso esta repartido en objetos mas explicitos.

## 5. `Window`: la ventana ya no es el contexto grafico

En OpenGL, GLFW te daba una ventana con contexto GL.

En Vulkan, `Window` solo hace dos cosas importantes:

- crear la ventana GLFW
- ayudar a crear la `VkSurfaceKHR`

La idea clave es esta:

- la ventana no es el "contexto de render"
- la `surface` es solo el puente entre Vulkan y el sistema de ventanas

## 6. `EngineDevice`: el equivalente mental al "contexto Vulkan"

`EngineDevice` concentra la base del sistema:

- `vk::raii::Context`
- `vk::raii::Instance`
- debug messenger
- `vk::raii::SurfaceKHR`
- GPU fisica
- dispositivo logico
- cola grafica
- cola de presentacion
- `CommandPool`

Si vienes de OpenGL, esta clase es lo mas parecido a sustituir:

- el contexto grafico
- la seleccion de GPU
- la inicializacion del driver

Solo que aqui todo eso esta separado y visible.

### 6.1 `Instance`

La `Instance` es la conexion de alto nivel con Vulkan.

No tiene un analogo exacto en OpenGL, pero mentalmente puedes pensarla como:

- "abrir la API"
- declarar que version quieres
- activar extensiones y validation layers

En este proyecto se comprueba que el loader soporte Vulkan 1.3.

### 6.2 Validation layers

En Debug se activa `VK_LAYER_KHRONOS_validation`.

Eso sustituye parte de la red de seguridad que en OpenGL muchas veces
delegabas al driver o ni siquiera veias.

El debug messenger recibe avisos y errores de validacion en tiempo de ejecucion.

### 6.3 Surface

La `surface` conecta Vulkan con la ventana creada por GLFW.

Es importante porque:

- la swapchain depende de ella
- la comprobacion de presentacion depende de ella
- no todas las queue families pueden presentar sobre una surface concreta

### 6.4 GPU fisica y dispositivo logico

`EngineDevice` distingue entre:

- `PhysicalDevice`: el hardware real disponible
- `Device`: la interfaz logica con la que luego creas pipelines, buffers, etc.

En OpenGL esa separacion suele estar escondida.

En Vulkan es central.

### 6.5 Queue families

Aqui ya aparece una de las grandes diferencias con OpenGL.

En Vulkan no asumes que exista una sola cola para todo. Debes buscar familias de
colas con capacidades concretas.

Este proyecto necesita:

- una familia con capacidad grafica
- una familia con capacidad de presentacion

Pueden coincidir o no.

### 6.6 Features del dispositivo

El engine actual pide varias features de forma explicita:

- `shaderDrawParameters`
- `dynamicRendering`
- `extendedDynamicState`
- `samplerAnisotropy`

Esto es muy Vulkan:

- no basta con que la GPU "mas o menos pueda"
- debes pedir explicitamente ciertas capacidades al crear el `Device`

## 7. `SwapChain`: los back buffers explicitos

La `SwapChain` es el reemplazo explicito del mecanismo de doble o triple buffer
que en OpenGL usabas con `SwapBuffers` casi sin pensar.

En este proyecto `SwapChain` hace tres cosas:

- elegir formato de imagen
- elegir modo de presentacion
- crear una `ImageView` por cada imagen

### 7.1 Formato de superficie

Se intenta usar:

- `B8G8R8A8_SRGB`
- `SRGB_NONLINEAR`

Si no existe, se cae al primer formato disponible.

### 7.2 Present mode

Se prefiere `MAILBOX` y si no existe se usa `FIFO`.

Si vienes de OpenGL:

- `FIFO` se parece a vsync clasico
- `MAILBOX` se parece mas a una cola con menor latencia si esta disponible

### 7.3 Image views

Las imagenes de swapchain no se suelen usar "a pelo".
Primero creas una `ImageView`.

Piensa en una `ImageView` como:

- una vista tipada y acotada de una imagen
- algo parecido a como en OpenGL adjuntabas un recurso concreto a un FBO

## 8. `Pipeline`: aqui ya no hay `RenderPass` clasico

La `Pipeline` actual ya no depende de `RenderPass`.

Eso es una diferencia importante frente a la fase anterior del proyecto.

Ahora la pipeline se crea con:

- shaders cargados desde SPIR-V
- `vk::PipelineRenderingCreateInfo`
- viewport y scissor dinamicos
- estado fijo de rasterizado, multisampling y color blend

### 8.1 Que significa `dynamic rendering`

En el camino clasico de Vulkan tenias:

- `RenderPass`
- `Framebuffer`
- luego `vkCmdBeginRenderPass`

Con `dynamic rendering` haces otra cosa:

- describes el attachment directamente al grabar el command buffer
- usas `beginRendering()` / `endRendering()`
- ya no necesitas `RenderPass` ni `Framebuffer` persistentes para este caso

Eso reduce boilerplate y se parece un poco mas al modelo mental de "quiero
renderizar ahora sobre esta imagen concreta".

### 8.2 Shader Slang unico

El engine ahora usa un solo archivo:

- `shaders/09_shader_base.slang`

Ese archivo contiene dos entry points:

- `vertMain`
- `fragMain`

El compilador Slang genera un SPIR-V unico y la pipeline usa el mismo modulo para
ambas etapas, indicando entry points distintos.

Esto es importante para aprender:

- ya no pienses en "siempre un archivo `.vert` y uno `.frag`"
- piensa en "modulos SPIR-V con entry points de shader"

### 8.3 Por que no hay vertex input

La pipeline define:

- cero bindings de vertex buffer
- cero atributos de vertex input

Eso significa:

- no hay VAO/VBO equivalente directo
- el vertex shader genera la geometria por `SV_VertexID`

Es una forma minima de arrancar porque evita meter buffers demasiado pronto.

## 9. `Application`: el orquestador del renderer

`Application` coordina la vida del ejemplo:

- ventana
- contexto Vulkan
- swapchain
- pipeline
- command buffers
- sincronizacion
- main loop

Si vienes de OpenGL, esta clase ocupa el hueco del antiguo `main` grande donde
ponias todo junto.

### 9.1 Inicializacion real

El orden actual es:

1. `InitWindow()`
2. `EngineDevice`
3. `CreateRenderResources()`
4. `CreateCommandBuffers()`
5. `CreateSyncObjects()`

Dentro de `CreateRenderResources()`:

1. crear `SwapChain`
2. crear `Pipeline`
3. inicializar el layout conocido de cada imagen de swapchain como `Undefined`

Ese ultimo punto importa porque en Vulkan el layout de imagen no es un detalle
interno: forma parte del contrato de uso del recurso.

## 10. Command buffers: en Vulkan primero grabas

En OpenGL una draw call actua enseguida sobre el estado actual.

En Vulkan el trabajo se graba primero:

1. `begin()`
2. hacer transiciones de layout
3. fijar viewport y scissor
4. `beginRendering()`
5. bind de pipeline
6. `draw(3, 1, 0, 0)`
7. `endRendering()`
8. transicionar a `PresentSrcKHR`
9. `end()`

La idea clave es esta:

- `vkCmdDraw` no "dibuja ahora"
- `vkCmdDraw` deja grabada la orden
- la ejecucion real ocurre al hacer submit a la cola

## 11. Layout transitions: en OpenGL casi no pensabas en esto

Una diferencia grande con OpenGL es que aqui el engine controla explicitamente
en que layout esta cada imagen de swapchain.

Antes de renderizar:

- `Undefined` o el layout anterior
- pasa a `ColorAttachmentOptimal`

Despues de renderizar:

- pasa a `PresentSrcKHR`

Eso refleja una idea muy Vulkan:

- una imagen no es solo "una textura"
- tambien tiene un estado de uso sincronizado con la GPU

En OpenGL buena parte de esto estaba escondido por el driver.

## 12. `DrawFrame()`: que hace realmente dibujar un frame

En este proyecto, dibujar un frame significa:

1. esperar al fence del frame actual
2. adquirir una imagen de la swapchain
3. esperar si esa imagen aun estaba en uso
4. resetear y regrabar el command buffer de esa imagen
5. hacer submit a la cola grafica
6. presentar la imagen
7. avanzar al siguiente frame en vuelo

Si vienes de OpenGL, esto sustituye mentalmente a:

1. `glClear`
2. `glDraw*`
3. `SwapBuffers`

La diferencia es que aqui esas tres ideas se abren en muchas piezas explicitas.

## 13. Sincronizacion: la parte que OpenGL escondia

OpenGL te ocultaba casi toda la sincronizacion entre CPU, GPU y presentacion.

Aqui el engine usa:

- `m_ImageAvailableSemaphores`
- `m_RenderFinishedSemaphores`
- `m_InFlightFences`
- `m_ImagesInFlight`

### 13.1 `imageAvailable`

Le dice a la GPU:

- no empieces a consumir la imagen hasta que la swapchain la haya entregado

### 13.2 `renderFinished`

Le dice al sistema de presentacion:

- no presentes hasta que la GPU haya terminado de renderizar

### 13.3 `inFlightFences`

Le dicen a la CPU:

- no reutilices este slot de frame hasta que la GPU haya terminado

### 13.4 `imagesInFlight`

Evita que una imagen concreta de swapchain se pise con trabajo de un frame
anterior.

## 14. Que hace Slang en este proyecto

El pipeline de shaders ahora es:

1. escribir `09_shader_base.slang`
2. compilarlo con `slangc`
3. generar `09_shader_base.spv`
4. cargar ese modulo desde `Pipeline`
5. usar `vertMain` y `fragMain`

Ventajas pedagogicas:

- un solo archivo para seguir el flujo
- shared code mas natural si luego crece
- mas cercano a pipelines modernos de shaders

## 15. Cosas del repo que ya no son la ruta principal

Si lees el proyecto, veras clases como:

- `RenderPass`
- `Framebuffers`

Ahora mismo sirven mas como referencia historica que como parte del flujo activo.

La ruta que debes estudiar primero es:

- `Window`
- `EngineDevice`
- `SwapChain`
- `Pipeline`
- `Application`
- `09_shader_base.slang`

## 16. Que te conviene aprender aqui antes de seguir

Antes de pasar a texturas, mallas o materiales, intenta dominar estas ideas:

1. `Instance`, `Device`, `Surface` y `SwapChain`
2. diferencia entre GPU fisica y dispositivo logico
3. queue families y submit
4. command buffers
5. layouts de imagen
6. `dynamic rendering`
7. sincronizacion basica de frames

Si eso queda claro, el resto de Vulkan deja de parecer una lista arbitraria de
objetos.

## 17. Que falta todavia para un renderer mas real

El proyecto actual es bueno para aprender el esqueleto, pero aun faltan piezas
importantes:

- recreacion de swapchain al cambiar tamano o al recibir `OutOfDate/Suboptimal`
- vertex buffers reales
- index buffers
- uniform buffers
- descriptor sets
- texturas
- depth attachment
- push constants
- multiples pipelines o materiales

## 18. Resumen corto

Si vienes de OpenGL, la mejor traduccion mental del engine actual es esta:

- `Window` = crear ventana sin contexto grafico implicito
- `EngineDevice` = construir el contexto Vulkan explicito
- `SwapChain` = gestionar back buffers de presentacion
- `Pipeline` = empaquetar gran parte del estado grafico por adelantado
- `09_shader_base.slang` = definir vertex + fragment en un solo shader module
- `CommandBuffer` = grabar trabajo antes de ejecutarlo
- semaforos y fences = reemplazar la sincronizacion implicita del driver
- `dynamic rendering` = renderizar sin `RenderPass`/`Framebuffer` clasicos

Si entiendes bien esas ideas, ya no estas "copiando Vulkan".
Ya estas empezando a leerlo con un modelo mental correcto.
