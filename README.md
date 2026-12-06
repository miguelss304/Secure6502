# Secure6502

Emulador del microprocesador MOS 6502 (NMOS) en C++20, con una extensión experimental de **aislamiento de memoria y modos de privilegio** (`USER` / `SUPERVISOR`). El proyecto también incluye un depurador con desensamblador y escenarios de demostración. La interfaz gráfica (Qt Widgets + QML) está planificada y aún no se ha implementado.

La idea central es comparar el mismo programa en dos modos:

- **Modo clásico:** se comporta como un 6502 original, sin protección alguna.
- **Modo Secure6502:** un bus interceptor (`SecureMemoryBus`) valida cada acceso con permisos `R`/`W`/`X` según el modo de privilegio, bloquea las violaciones y las registra.

## Requisitos

- CMake 3.20 o superior
- Compilador con soporte de C++20 (GCC, Clang o MSVC)

El núcleo, la seguridad y el depurador no dependen de Qt. Qt 6 solo será necesario cuando se construya la interfaz gráfica.

## Compilación

Linux / macOS:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/secure6502_cli
```

Windows (PowerShell):

```powershell
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
.\build\secure6502_cli.exe
```

Con generadores multi-configuración (por ejemplo, Visual Studio) indica la configuración al compilar: `cmake --build build --config Debug`.

> **Importante:** compila en `Debug` para ejecutar las pruebas. En `Release` se define `NDEBUG` y los `assert` quedan desactivados, por lo que las pruebas pasarían sin verificar nada.

## Experimentos comparativos (CLI)

`secure6502_cli` ejecuta los 4 experimentos del proyecto y compara el 6502 clásico con Secure6502:

| # | Nombre | Qué hace el programa de usuario |
| :--- | :--- | :--- |
| 1 | `corruption` | Un puntero corrupto sobrescribe datos del supervisor (`$D000`) |
| 2 | `nx` | Salta a un payload inyectado en una zona de datos (`$0300`) |
| 3 | `leak` | Lee un secreto del supervisor (`$D010`) y lo copia a su zona de datos |
| 4 | `syscall` | Llamada legítima al sistema (`BRK` → supervisor → `RTI`) |

```bash
./build/secure6502_cli --list                       # lista los experimentos
./build/secure6502_cli                              # todos, en las 3 configuraciones
./build/secure6502_cli --example nx                 # uno solo (por número o nombre)
./build/secure6502_cli --mode secure --policy vector
./build/secure6502_cli --csv > resultados.csv       # salida para tablas del artículo
```

Cada experimento se ejecuta en tres configuraciones: **clásico**, **Secure6502 con `HALT`** y **Secure6502 con `VECTOR`**. La salida incluye pasos, ciclos, tráfico del bus, violaciones registradas y el valor de una *sonda* de memoria que indica si el sistema fue comprometido. Opciones completas con `--help`.

> Los contadores del bus cuentan solo los accesos que llegan a la memoria física: un acceso bloqueado por la MPU no se contabiliza.

## Pruebas

```bash
ctest --test-dir build --output-on-failure
```

En Windows con generadores multi-configuración añade `-C Debug`. En PowerShell 5.1 no uses `&&` para encadenar comandos; ejecútalos por separado o con `;`.

| Prueba | Qué verifica |
| :--- | :--- |
| `AddressingAndMemoryTests` | Protección RAM/ROM, wrap-around de página cero, penalización por cruce de página, bug de `JMP ($xxFF)`, ciclos de ramas |
| `ALUAndFlagsTests` | `ADC`/`SBC` binario y BCD, banderas `N V Z C`, `BIT`, desplazamientos y rotaciones, `CMP`, `INC`/`DEC` |
| `StackAndInterruptsTests` | `JSR`/`RTS`, `PHP`/`PLP`, `PHA`/`PLA`, `TXS`/`TSX`, `IRQ`, `NMI`, `BRK`/`RTI` |
| `SecurityExtensionTests` | Los 4 experimentos de seguridad (escritura, ejecución en datos, lectura confidencial, llamada al sistema) |
| `SecurityHardeningTests` | Ciclo de reloj en eventos, `BRK` anidado, `RTI` falsificado sin escalada de privilegios, contexto restaurable tras una violación |
| `ViolationHandlerTests` | Política `VECTOR`: excepciones precisas, manejador del supervisor y falta fatal del supervisor |
| `ExperimentsTests` | Los 4 experimentos comparativos en modo clásico, `HALT` y `VECTOR`, y ausencia de sobrecosto de ciclos en un programa legítimo |
| `DebuggerAndDisassemblerTests` | Desensamblador, breakpoints, traza y escenarios de demostración |
| `FunctionalROMTest` | Suite de Klaus Dormann (ver abajo) |

### Certificación con el 6502 Functional Test de Klaus Dormann

`FunctionalROMTest` necesita el binario de la suite, que **no se versiona** en el repositorio (64 KB, licencia GPL). Sin él, el test se marca como *Skipped*.

1. Descarga `6502_functional_test.bin` desde el repositorio [Klaus2m5/6502_65C02_functional_tests](https://github.com/Klaus2m5/6502_65C02_functional_tests) (carpeta `bin_files`).
2. Colócalo en `tests/roms/6502_functional_test.bin` (el archivo debe medir exactamente 65536 bytes).
3. Ejecuta:

```bash
ctest --test-dir build -R FunctionalROMTest -V
```

El test pasa si la ejecución queda atrapada en `PC = $3469`. Si falla, imprime la dirección de la trampa y los registros; busca esa dirección en el archivo `6502_functional_test.lst` para identificar la prueba que falló.

## Arquitectura

```text
[ CPU 6502 ] --> [ SecureMemoryBus (MPU + Privilegios) ] --> [ MemorySystem (64 KB) ]
                          |
                          +--> ¿Violación? --> [ SecurityLogger ] + [ ExceptionManager ]
```

`CPU` solo depende de la interfaz `IMemoryBus`, así que puede ejecutarse directamente sobre `MemorySystem` (modo clásico) o a través de `SecureMemoryBus` (modo protegido) sin modificar el núcleo.

```text
include/ y src/
├── core/       CPU, modos de direccionamiento, instrucciones, registros
├── memory/     MemorySystem (64 KB, páginas RAM/ROM/UNMAPPED), IMemoryBus
├── security/   SecureMemoryBus, MemoryProtection (MPU), PrivilegeManager,
│               SecurityLogger, ExceptionManager, tipos de seguridad
├── debugger/   Debugger (step/run, breakpoints, traza), Disassembler
├── examples/   Catálogo de los 4 experimentos y ejecutor de métricas
└── main.cpp    Ejecutable de consola (secure6502_cli)
tests/          Pruebas automatizadas (CTest)
docs/           Roadmap técnico del proyecto
```

### Núcleo

- Los 151 *opcodes* oficiales del 6502 NMOS y los 13 modos de direccionamiento.
- Aritmética binaria y decimal (BCD), pila, saltos, ramas e interrupciones (`BRK`, `RTI`, `IRQ`, `NMI`).
- Conteo de ciclos, incluyendo penalización por cruce de página y por rama tomada.
- Comportamiento de hardware del NMOS, como el bug de `JMP ($xxFF)`.

### Extensión de seguridad

La MPU divide los 64 KB en 256 páginas de 256 bytes, cada una con permisos `R`/`W`/`X` independientes para `USER` y `SUPERVISOR`. Tras `reset()` la política base es *zero-trust*: el supervisor tiene `RWX` y el usuario no tiene acceso hasta configurar regiones.

Mapa de memoria de la política por defecto (`Debugger`):

| Región | Uso | USER | SUPERVISOR |
| :--- | :--- | :---: | :---: |
| `$0000–$01FF` | Página cero y pila | `RW-` | `RW-` |
| `$0200–$03FF` | Datos de usuario | `RW-` | `RW-` |
| `$8000–$9FFF` | Código de usuario | `R-X` | `RWX` |
| `$C000–$CFFF` | Código del supervisor | `---` | `R-X` |
| `$D000–$DFFF` | Datos del supervisor | `---` | `RW-` |
| `$FF00–$FFFF` | Vectores del sistema | `---` | `R-X` |

El resto del espacio queda sin acceso para `USER` y con `RWX` para `SUPERVISOR`.

Comportamiento principal:

- **Llamadas al sistema:** `BRK` desde `USER` guarda el modo, eleva a `SUPERVISOR` y salta al vector `$FFFE–$FFFF`. `RTI` restaura el modo anterior.
- **Violaciones:** un acceso no autorizado se bloquea sin alterar la memoria, se registra en `SecurityLogger` y lanza una `SecurityException`. Quedan registrados el `PC` de la instrucción, la dirección, el tipo de acceso, el modo activo y el ciclo de reloj.
- **Política de violaciones** (`Debugger::setViolationPolicy`):
  - `HALT` (por defecto): la ejecución se detiene en estado `SECURITY_VIOLATION`.
  - `VECTOR`: una violación de `USER` restaura los registros al inicio de la instrucción (excepción precisa) y salta al manejador del supervisor en el vector `$FFF8–$FFF9`. El manejador termina con `RTI` y debe redirigir la dirección de retorno apilada, o la instrucción se reejecutaría y volvería a fallar. Una violación cometida por el propio supervisor es fatal.
- **Sin escalada por `RTI`:** un `RTI` ejecutado por `USER` no puede elevar privilegios, porque el modo restaurado sale de la pila de modos y no de la pila de datos.
- **Interruptor:** `SecureMemoryBus::setEnabled(false)` desactiva toda la validación (modo clásico).

### Depurador y escenarios de demostración

`Debugger` ofrece ejecución paso a paso o por lotes, breakpoints, traza circular de las últimas 256 instrucciones y captura de violaciones. Incluye cinco escenarios precargados (`loadDemoScenario`), pensados para ejecutarse con la seguridad activada y desactivada (cada uno fija su propia política de violaciones):

| Escenario | Qué demuestra |
| :--- | :--- |
| `WRITE_CORRUPTION` | `USER` intenta sobrescribir datos del supervisor en `$D000` |
| `NX_EXECUTION` | `USER` salta a ejecutar código inyectado en una zona de datos (`$0300`) |
| `READ_LEAK` | `USER` intenta leer un secreto del supervisor en `$D010` |
| `SYSCALL_BRK` | Llamada legítima: `USER → BRK → SUPERVISOR → RTI → USER` |
| `VIOLATION_HANDLER` | `USER` viola la MPU; el supervisor atiende la excepción (política `VECTOR`), registra la falta y el usuario retoma la ejecución |

## Estado del proyecto

- [x] Núcleo del 6502 NMOS (certificado con el test de Klaus Dormann)
- [x] Subsistema de memoria con regiones RAM/ROM y carga de binarios
- [x] Extensión de seguridad (MPU, privilegios, excepciones, registro de eventos)
- [x] Política de violaciones configurable (`HALT` / `VECTOR`) con excepciones precisas
- [x] Depurador y desensamblador
- [x] Batería de pruebas automatizadas con CTest
- [x] Programas de ejemplo y CLI para los 4 experimentos (clásico vs. protegido, con métricas y CSV)
- [ ] Interfaz gráfica Qt Widgets + QML
- [ ] Experimentación, artículo IEEE y sustentación

El plan detallado está en [`docs/roadmap.md`](docs/roadmap.md).