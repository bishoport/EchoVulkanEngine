@echo off
setlocal

if "%VULKAN_SDK%"=="" (
    echo Error: VULKAN_SDK no esta definido.
    exit /b 1
)

"%VULKAN_SDK%\Bin\slangc.exe" -target spirv -profile glsl_450 -fvk-use-entrypoint-name -o 09_shader_base.spv 09_shader_base.slang
if errorlevel 1 exit /b 1
