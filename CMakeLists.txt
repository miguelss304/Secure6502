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