cmake_minimum_required(VERSION 3.20)
project(Secure6502 VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Advertencias recomendadas para mantener código limpio
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# 1. Librería estática del núcleo (0 dependencias gráficas)
add_library(secure6502_core STATIC
    src/core/CPU.cpp
    src/core/AddressingModes.cpp
    src/core/Instructions_LoadStore.cpp
    src/core/Instructions_ALU.cpp
    src/core/Instructions_Control.cpp
    src/memory/MemorySystem.cpp
)

target_include_directories(secure6502_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# 2. Ejecutable de consola para validación del núcleo
add_executable(secure6502_cli
    src/main.cpp
)

target_link_libraries(secure6502_cli
    PRIVATE
        secure6502_core
)