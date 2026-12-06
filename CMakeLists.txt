cmake_minimum_required(VERSION 3.20)
project(Secure6502 VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Librería estática del núcleo + seguridad + debugger (100% independiente de Qt)
add_library(secure6502_core STATIC
    src/core/CPU.cpp
    src/core/AddressingModes.cpp
    src/core/Instructions_LoadStore.cpp
    src/core/Instructions_ALU.cpp
    src/core/Instructions_Control.cpp
    src/memory/MemorySystem.cpp
    src/security/PrivilegeManager.cpp
    src/security/MemoryProtection.cpp
    src/security/ExceptionManager.cpp
    src/security/SecurityLogger.cpp
    src/security/SecureMemoryBus.cpp
    src/debugger/Disassembler.cpp
    src/debugger/Debugger.cpp
    src/debugger/Debugger.cpp
    src/examples/ExamplePrograms.cpp
)
target_include_directories(secure6502_core PUBLIC include)

# Ejecutable de consola
add_executable(secure6502_cli src/main.cpp)
target_link_libraries(secure6502_cli PRIVATE secure6502_core)

# Batería de pruebas automatizadas (CTest)
enable_testing()

add_executable(test_addressing tests/test_addressing.cpp)
target_link_libraries(test_addressing PRIVATE secure6502_core)
add_test(NAME AddressingAndMemoryTests COMMAND test_addressing)

add_executable(test_alu_flags tests/test_alu_flags.cpp)
target_link_libraries(test_alu_flags PRIVATE secure6502_core)
add_test(NAME ALUAndFlagsTests COMMAND test_alu_flags)

add_executable(test_stack_interrupts tests/test_stack_interrupts.cpp)
target_link_libraries(test_stack_interrupts PRIVATE secure6502_core)
add_test(NAME StackAndInterruptsTests COMMAND test_stack_interrupts)

add_executable(test_security tests/test_security.cpp)
target_link_libraries(test_security PRIVATE secure6502_core)
add_test(NAME SecurityExtensionTests COMMAND test_security)

add_executable(test_debugger tests/test_debugger.cpp)
target_link_libraries(test_debugger PRIVATE secure6502_core)
add_test(NAME DebuggerAndDisassemblerTests COMMAND test_debugger)

add_executable(test_functional_rom tests/test_functional_rom.cpp)
target_link_libraries(test_functional_rom PRIVATE secure6502_core)
add_test(NAME FunctionalROMTest
         COMMAND test_functional_rom
         WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

set_tests_properties(FunctionalROMTest PROPERTIES SKIP_RETURN_CODE 77)
add_executable(test_security_hardening tests/test_security_hardening.cpp)
target_link_libraries(test_security_hardening PRIVATE secure6502_core)
add_test(NAME SecurityHardeningTests COMMAND test_security_hardening)

add_executable(test_violation_handler tests/test_violation_handler.cpp)
target_link_libraries(test_violation_handler PRIVATE secure6502_core)
add_test(NAME ViolationHandlerTests COMMAND test_violation_handler)

add_executable(test_examples tests/test_examples.cpp)
target_link_libraries(test_examples PRIVATE secure6502_core)
add_test(NAME ExperimentsTests COMMAND test_examples)

# Interfaz gráfica (opcional): se construye solo si Qt 6 está disponible
option(SECURE6502_BUILD_UI "Construir la interfaz Qt si Qt 6 esta disponible" ON)
option(SECURE6502_UI_QML "Incluir el diagrama QML animado en la interfaz" ON)

if(SECURE6502_BUILD_UI)
    set(_qt_components Widgets)
    if(SECURE6502_UI_QML)
        list(APPEND _qt_components Quick QuickWidgets)
    endif()
    find_package(Qt6 QUIET COMPONENTS ${_qt_components})

    if(Qt6_FOUND)
        set(CMAKE_AUTOMOC ON)

        # add_executable normal (no qt_add_executable): evita el paso qmlimportscan
        add_executable(secure6502_ui
            src/ui_main.cpp
            src/application/EmulatorController.cpp
            ui/MainWindow.cpp
            ui/MemoryModel.cpp
        )
        target_include_directories(secure6502_ui PRIVATE src ui)
        target_link_libraries(secure6502_ui PRIVATE secure6502_core Qt6::Widgets)

        if(SECURE6502_UI_QML)
            qt_add_resources(secure6502_ui "diagram"
                PREFIX "/"
                FILES ui/qml/Diagram.qml)
            target_link_libraries(secure6502_ui PRIVATE Qt6::Quick Qt6::QuickWidgets)
            target_compile_definitions(secure6502_ui PRIVATE SECURE6502_WITH_QML)
        endif()

        if(MSVC)
            target_compile_options(secure6502_ui PRIVATE /utf-8)
        endif()
        if(WIN32)
            set_target_properties(secure6502_ui PROPERTIES WIN32_EXECUTABLE ON)
        endif()
    else()
        message(STATUS "Qt 6 no encontrado: se omite secure6502_ui")
    endif()
endif()