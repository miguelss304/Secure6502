# Secure6502 — Roadmap Técnico y Guía de Implementación

> **Estado actual del proyecto:** el **Frente A** (núcleo del 6502), el **Frente B** (memoria y validación funcional, Hito 2) y la **Etapa 4** (extensión de seguridad, Hito 3) están completados. El núcleo fue certificado con el *6502 Functional Test* de Klaus Dormann (`PC = $3469`) y la batería de `ctest` pasa al 100% (9 suites). La extensión de seguridad incluye una política de violaciones configurable (`HALT` o `VECTOR`, con excepciones precisas) y registra el ciclo de reloj de cada infracción. También existe un depurador con desensamblador, cinco escenarios de demostración y un cargador de consola (`secure6502_cli`) que ejecuta los 4 experimentos comparativos en modo clásico y protegido, con métricas y salida CSV. También existe una interfaz Qt Widgets + QML (`secure6502_ui`) que muestra en vivo registros, desensamblado, memoria, modo de privilegio y violaciones. **Pendiente:** capturas de los experimentos y entregables académicos (artículo y sustentación).

---

## Tabla de Contenidos
1. [Resumen de Hitos](#1-resumen-de-hitos)
2. [Trabajo Completado](#2-trabajo-completado)
3. [Programas de Ejemplo y Cargador CLI](#3-programas-de-ejemplo-y-cargador-cli)
4. [Fase Visual: Interfaz Híbrida Qt Widgets + QML (Etapas 3 y 5)](#4-fase-visual-interfaz-híbrida-qt-widgets--qml-etapas-3-y-5)
5. [Fase Final: Experimentación, Artículo IEEE y Sustentación (Etapa 6)](#5-fase-final-experimentación-artículo-ieee-y-sustentación-etapa-6)
6. [Flujo de Trabajo en Equipo (Git y Codespaces vs. Local)](#6-flujo-de-trabajo-en-equipo-git-y-codespaces-vs-local)

---

## 1. Resumen de Hitos

| Hito | Criterio de cierre | Estado |
| :--- | :--- | :---: |
| **Frente A** | 13 modos de direccionamiento, 151 *opcodes* oficiales, pila e interrupciones | ✅ Completado |
| **Hito 2 (Frente B)** | `ctest` al 100% y el test de Klaus Dormann alcanza `$3469` | ✅ Completado |
| **Hito 3 (Etapa 4)** | Un mismo binario corrompe datos del sistema sin seguridad y es bloqueado con `Secure6502` activo | ✅ Completado |
| **Depurador** | Ejecución paso a paso, breakpoints, traza, desensamblador y escenarios de demostración | ✅ Completado |
| **Cierre de seguridad** | Política de violaciones (`HALT`/`VECTOR`), excepciones precisas, ciclo en eventos y decisiones de diseño documentadas | ✅ Completado |
| **Programas de ejemplo y CLI** | Los 4 experimentos ejecutables en modo clásico y protegido, con métricas y CSV | ✅ Completado |
| **Interfaz Qt/QML** | La interfaz ejecuta los escenarios mostrando en vivo registros, desensamblado, memoria, modo de privilegio y violaciones | ✅ Completado |
| **Etapa 6** | Experimentos, artículo IEEE y sustentación | ⏳ Pendiente |

---

## 2. Trabajo Completado

### 2.1. Núcleo del 6502 (Frente A)
* Tabla de instrucciones (`lookup_`) con los 151 *opcodes* oficiales y los 13 modos de direccionamiento.
* Aritmética binaria y decimal (BCD del NMOS), operaciones lógicas, comparaciones, desplazamientos, pila, saltos y ramas.
* Interrupciones: `BRK`, `RTI`, `IRQ` y `NMI`.
* Conteo de ciclos con penalización por cruce de página y por rama tomada, y bug de hardware de `JMP ($xxFF)`.
* El núcleo depende únicamente de la interfaz `IMemoryBus`, sin acoplamiento a Qt ni a la política de seguridad.

### 2.2. Subsistema de memoria y validación (Frente B)
* `MemorySystem` de 64 KB dividido en 256 páginas de 256 bytes con tipos `RAM`, `ROM` y `UNMAPPED`. Las escrituras en `ROM`/`UNMAPPED` se ignoran, y las lecturas en `UNMAPPED` devuelven `$FF`.
* Cargadores `loadBytes()`, `loadProgram()` y `loadBinary()`, más `setResetVector()`.
* Telemetría del bus: `readCount()`, `writeCount()`, `fetchCount()` y `resetStats()`.
* `peek()` de solo lectura sin efectos secundarios, usado por el `Disassembler` para no alterar los contadores del bus.
* Pruebas con `CTest`:

| Prueba | Cobertura |
| :--- | :--- |
| `test_addressing` | RAM/ROM, wrap-around de página cero (`ZPX`, `IZX`), penalización por cruce de página (`ABX`, `ABY`, `IZY`), escrituras sin penalización, bug de `JMP ($xxFF)`, ciclos de ramas |
| `test_alu_flags` | `ADC`/`SBC` binario y BCD (casos límite), banderas `N V Z C`, `BIT`, desplazamientos y rotaciones en acumulador y memoria, `CMP`, `INC`/`DEC` |
| `test_stack_interrupts` | `JSR`/`RTS`, `PHP`/`PLP`, `PHA`/`PLA`, `TXS`/`TSX`, `IRQ` enmascarada, `NMI`, `BRK`/`RTI`, halt-on-BRK |
| `test_functional_rom` | *6502 Functional Test* de Klaus Dormann (`tests/roms/6502_functional_test.bin`, no versionado). Se marca como *Skipped* si falta la ROM |

### 2.3. Extensión de seguridad Secure6502 (Etapa 4)
Arquitectura de intercepción mediante *Proxy* sobre `IMemoryBus`:

```text
[ CPU 6502 ] ---> [ SecureMemoryBus (MPU + Privilegios) ] ---> [ MemorySystem (64 KB) ]
                           |
                           +---> ¿Violación? ---> [ SecurityLogger ] + [ ExceptionManager ]
```

* **`SecureMemoryBus`:** con `setEnabled(false)` reenvía todo al `MemorySystem` (modo MOS 6502 clásico). Con seguridad activa valida `read()`, `write()` y `fetch()` antes de tocar la memoria. Conecta los callbacks de `BRK` y `RTI` de la CPU mediante `attachToCpu()`.
* **`PrivilegeManager`:** modo actual (`SUPERVISOR` tras `reset()`, o `USER` con `dropToUser()`) y pila de contexto para llamadas al sistema anidadas, con `contextDepth()` para consultar su profundidad.
* **`MemoryProtection` (MPU):** tabla de 256 páginas con permisos `R`/`W`/`X` independientes para `USER` y `SUPERVISOR`. Tras `reset()` aplica política *zero-trust*: el supervisor tiene `RWX` y el usuario no tiene acceso.
* **`SecurityLogger`:** historial de `SecurityViolationEvent` con `PC` de la instrucción, dirección objetivo, tipo de acceso (`READ`/`WRITE`/`EXECUTE`), modo activo, motivo y **ciclo de reloj** (ciclos de CPU acumulados al iniciar la instrucción infractora).
* **`ExceptionManager`:** ante una violación registra el evento, eleva a `SUPERVISOR` y lanza `SecurityException`.
* **Transiciones controladas:** `BRK` desde `USER` guarda el modo, sube a `SUPERVISOR` y salta a `$FFFE–$FFFF`; `RTI` restaura el modo previo.

**Mapa de memoria de la política por defecto** (`Debugger::applyDefaultSecurityPolicy()`):

| Región | Uso | USER | SUPERVISOR |
| :--- | :--- | :---: | :---: |
| `$0000–$01FF` | Página cero y pila | `RW-` | `RW-` |
| `$0200–$03FF` | Datos de usuario | `RW-` | `RW-` |
| `$8000–$9FFF` | Código de usuario | `R-X` | `RWX` |
| `$C000–$CFFF` | Código del supervisor | `---` | `R-X` |
| `$D000–$DFFF` | Datos del supervisor | `---` | `RW-` |
| `$FF00–$FFFF` | Vectores del sistema | `---` | `R-X` |

El resto del espacio queda sin acceso para `USER` y con `RWX` para `SUPERVISOR`.

**Política de violaciones** (`Debugger::setViolationPolicy`):

| Política | Comportamiento |
| :--- | :--- |
| `HALT` (por defecto) | La ejecución se detiene en estado `SECURITY_VIOLATION`; la memoria queda intacta y el evento se registra. |
| `VECTOR` | Una violación cometida por `USER` restaura los registros al inicio de la instrucción (`CPU::abortInstruction()`), apila el contexto y salta al **vector `$FFF8–$FFF9`** en modo `SUPERVISOR` (`CPU::enterException()`). El manejador decide cómo continuar y termina con `RTI`. |

Reglas del modelo:

* **Excepciones precisas en registros y ciclos:** el manejador ve el `PC` de la instrucción infractora. Como un `RTI` sin modificar reejecutaría la instrucción y volvería a fallar, el manejador debe redirigir la dirección de retorno apilada (el escenario `VIOLATION_HANDLER` lo hace). *Limitación:* en instrucciones con varias escrituras (`JSR`, `BRK`), las escrituras previas al fallo no se deshacen; quedan por encima del `SP` y son inofensivas.
* **Falta del supervisor = fatal:** solo las violaciones de `USER` se entregan al manejador; una violación cometida en modo `SUPERVISOR` detiene la ejecución, lo que evita bucles de doble falta.
* **Contexto de privilegio:** una violación se comporta como una excepción de hardware, simétrica a `BRK`: apila el modo actual y sube a `SUPERVISOR`. Con `HALT`, `reset()` limpia el contexto; con `VECTOR`, el `RTI` del manejador lo restaura.
* **`RTI` desde `USER`:** con la pila de modos vacía el modo resultante es `USER`; un marco de pila falsificado no permite escalar privilegios (la ejecución en regiones del supervisor falla por falta de permiso `X`).
* **Instrucciones privilegiadas:** `SEI`, `CLI`, `PLP` y `TXS` no se restringen. Solo afectan al propio programa y la página de pila ya está protegida por la MPU; restringirlas rompería la compatibilidad con programas clásicos sin ganar protección real. Queda como limitación documentada.

**Pruebas:**

| Prueba | Cobertura |
| :--- | :--- |
| `test_security` | Los 4 experimentos: corrupción de escritura, bloqueo de ejecución en datos, aislamiento de lectura y llamada al sistema `BRK → SUPERVISOR → RTI → USER` |
| `test_security_hardening` | Ciclo de reloj en eventos (escritura y ejecución), `BRK` anidado, `RTI` falsificado sin escalada de privilegios, contexto restaurable tras una violación |
| `test_violation_handler` | `abortInstruction()` y `enterException()`, escenario `VIOLATION_HANDLER` de extremo a extremo y falta fatal del supervisor |

### 2.4. Depurador (`src/debugger/`)
* `Debugger`: `step()`, `run(max_steps)`, breakpoints, traza circular de 256 entradas, estados (`READY`, `PAUSED`, `HALTED`, `SECURITY_VIOLATION`) y captura de la última violación.
* `Disassembler`: decodifica todos los modos de direccionamiento a partir de la tabla de instrucciones de la CPU.
* Escenarios precargados (`loadDemoScenario`): `WRITE_CORRUPTION`, `NX_EXECUTION`, `READ_LEAK`, `SYSCALL_BRK` y `VIOLATION_HANDLER` (violación atendida por el supervisor), ejecutables con la seguridad activada o desactivada. Cada escenario fija su propia política de violaciones: `VECTOR` solo en `VIOLATION_HANDLER`.
* La traza marca con `[VIOLACION]` las instrucciones infractoras atendidas por el manejador.
* `tests/test_debugger.cpp` verifica desensamblador, breakpoints, traza y escenarios de demostración.

---

## 3. Programas de Ejemplo y Cargador CLI

**Objetivo:** producir los programas que alimentan los experimentos del artículo y un cargador de consola que los ejecute en ambos modos y recolecte las métricas. **Estado: completado.**

**Rama:** `feature/examples`.

### 3.1. Decisiones de diseño de la extensión de seguridad (resueltas)

| Decisión | Resolución | Verificación |
| :--- | :--- | :--- |
| Política ante violaciones | `ViolationPolicy`: `HALT` por defecto o `VECTOR` (vector `$FFF8–$FFF9`). Solo las violaciones de `USER` llegan al manejador; una falta del supervisor es fatal | `test_violation_handler` |
| Estado de la CPU tras una violación | Excepciones precisas en registros y ciclos (`abortInstruction()`). Limitación: las escrituras múltiples previas al fallo (`JSR`, `BRK`) no se deshacen | `test_violation_handler` |
| Pila de modos tras una violación | La violación es una excepción de hardware simétrica a `BRK`: apila el modo y sube a `SUPERVISOR`. El `RTI` del manejador lo restaura; con `HALT`, `reset()` lo limpia | `test_security_hardening` |
| `RTI` ejecutado desde `USER` | Con la pila de modos vacía el modo es `USER`; un marco falsificado no escala privilegios | `test_security_hardening` |
| Instrucciones privilegiadas | `SEI`, `CLI`, `PLP` y `TXS` no se restringen; limitación documentada | — |
| Ciclo de reloj en eventos | `SecurityViolationEvent::cycle`: ciclos acumulados al iniciar la instrucción infractora | `test_security_hardening` |

### 3.2. Catálogo de experimentos y ejecutor (`ExamplePrograms`)
Vive en la librería `secure6502_core` (`include/examples/ExamplePrograms.hpp`, `src/examples/ExamplePrograms.cpp`), de modo que lo reutilizan la CLI, las pruebas y la futura interfaz. Los programas se definen como bytes con el ensamblador 6502 comentado al lado de cada instrucción, sin dependencias de ensambladores externos.

| # | Nombre CLI | Programa de usuario | Sonda | Clásico | Secure6502 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| 1 | `corruption` | Un puntero corrupto en página cero escribe en `$D000` | `$D000` | `$AA → $FF` (corrompido) | `STA` bloqueado, `$D000` intacto |
| 2 | `nx` | `JMP` a un payload inyectado en `$0300` | `$0200` | `$00 → $99` (payload ejecutado) | Fetch rechazado antes de decodificar |
| 3 | `leak` | `LDA $D010` y copia del secreto a `$0200` | `$0200` | `$00 → $77` (secreto filtrado) | Lectura bloqueada, sin filtración |
| 4 | `syscall` | `BRK #$01`; el supervisor escribe `$88` en `$D000` y hace `RTI` | `$D000` | `$00 → $88` (servicio completado) | Igual, **con los mismos pasos y ciclos** |

Elementos comunes a todos los experimentos:
* **Vectores:** `RESET → $8000`, `BRK/IRQ → $C000` y violación de la MPU `→ $C100` (solo se usa con la política `VECTOR`).
* **Manejador de violaciones (`$C100`):** registra la falta en `$D001`, redirige el retorno apilado al punto de recuperación y ejecuta `RTI`.
* **Punto de recuperación (`$8100`):** el usuario marca `$0201 = $55` y termina.
* **Fin de programa:** bucle `JMP *`; el ejecutor detecta que el `PC` no cambia y da el programa por completado.
* **Sonda:** una dirección de memoria cuyo valor final indica si el sistema fue comprometido (o, en el experimento 4, si el servicio se completó).

`runExample(programa, seguridad, política, max_pasos)` ejecuta el experimento desde cero en un `Debugger` nuevo y devuelve un `ExperimentResult` con el resultado, los pasos, los ciclos (sin contar el reset), los contadores del bus, la primera violación registrada, el modo y `PC` finales y el valor de la sonda.

**Prueba:** `test_examples` (`ExperimentsTests`) fija el resultado de los 4 experimentos en las tres configuraciones (clásico, `HALT` y `VECTOR`) y verifica que el experimento 4 consume los mismos pasos y ciclos con y sin protección.

### 3.3. Cargador de consola (`secure6502_cli`)

```text
secure6502_cli [--list] [--example <n|nombre|all>] [--mode <classic|secure|both>]
               [--policy <halt|vector|both>] [--max-steps <n>] [--csv] [--help]
```

Por defecto ejecuta los 4 experimentos en tres configuraciones: **6502 clásico**, **Secure6502 con `HALT`** y **Secure6502 con `VECTOR`**. La tabla incluye pasos, ciclos, lecturas, escrituras y fetches del bus, número de violaciones, valor de la sonda y el detalle de cada violación (tipo de acceso, dirección, modo, `PC` y ciclo). Con `--csv` la salida está lista para las tablas del artículo:

```powershell
.\build\secure6502_cli.exe --csv > resultados.csv
```

### 3.4. Notas para interpretar los resultados
* **Contadores del bus:** miden solo los accesos que llegan a la memoria física. Un acceso bloqueado por la MPU nunca llega, así que en modo protegido los contadores pueden ser menores que en modo clásico.
* **Sin sobrecosto en ciclos:** la MPU valida en el mismo ciclo de bus, de modo que un programa legítimo (experimento 4) consume exactamente los mismos ciclos con y sin protección.
* **Un `RTI` sin modificar reejecutaría la instrucción infractora** (las excepciones son precisas), por lo que el manejador redirige la dirección de retorno al punto de recuperación.

> **Criterio de cierre (cumplido):** los 4 programas se ejecutan desde `secure6502_cli` en modo clásico y protegido, y `ctest` pasa al 100%.

---

## 4. Interfaz Híbrida Qt Widgets + QML (Etapas 3 y 5)

**Objetivo:** construir un entorno visual interactivo de depuración y monitoreo arquitectónico que consuma el estado del motor C++ sin duplicar lógica de emulación. **Estado: completado.**

**Rama:** `feature/qt-ui` (desarrollo local con Qt Creator; GitHub Codespaces no ejecuta ventanas nativas).

### 4.1. Puente C++ ↔ Interfaz (`EmulatorController`)
`src/application/EmulatorController.{hpp,cpp}` (hereda de `QObject`) envuelve al `Debugger`, que ya contiene la CPU, el bus seguro y la memoria:
* Expone propiedades (`Q_PROPERTY`: modo de privilegio, estado de ejecución, violaciones, `PC`, texto de la última violación) y slots (`run`, `pause`, `stepInstruction`, `reset`, `loadScenario`, `setSecurityEnabled`, `setViolationPolicyVector`, `setSpeed`, `toggleBreakpoint`).
* Un `QTimer` (~30 FPS) ejecuta lotes de instrucciones a la velocidad elegida y emite `stateUpdated()`. Detiene la ejecución ante un breakpoint, una violación fatal o el bucle final `JMP *` de los programas.
* Catálogo de 9 escenarios: las 5 demostraciones del `Debugger` y los 4 experimentos, cargados con `loadExample()`.
* Cambiar el interruptor de seguridad o la política reinicia el escenario, porque el modo de privilegio solo es coherente tras un reset.
* El núcleo (`secure6502_core`) permanece libre de dependencias de Qt.

### 4.2. Componentes (`ui/`)

| Componente | Archivo | Descripción |
| :--- | :--- | :--- |
| Ventana principal | `MainWindow` | `QMainWindow` con barra de herramientas, `QDockWidget`s y menú *Ver* para mostrar u ocultar paneles |
| Desensamblador | `MainWindow` | Instrucciones desde el `PC` con `Disassembler::disassembleRange()`; doble clic alterna breakpoints |
| Panel de CPU | `MainWindow` | Registros en hexadecimal, binario y decimal, banderas `N V B D I Z C`, insignia del modo, ciclos y violaciones |
| Visor de memoria | `MemoryModel` | `QAbstractTableModel` de los 64 KB con lectura por `peek()`; colores según la MPU, `PC` y última violación resaltados, columna ASCII y tooltips con permisos |
| Eventos de seguridad y traza | `MainWindow` | Tablas conectadas al `SecurityLogger` y a `traceHistory()`; las violaciones salen en rojo |
| Diagrama animado | `ui/qml/Diagram.qml` | Qt Quick dentro de un `QQuickWidget`: flujo `CPU → MPU/Bus → Memoria`, anillo de privilegio (`USER` azul, `SUPERVISOR` naranja) y animación de bloqueo |

### 4.3. Compilación y notas de entorno
* Requiere **Qt 6** (Widgets, Quick y QuickWidgets); probado con Qt 6.12.1 y MinGW 15.1 64-bit desde Qt Creator.
* Opciones de CMake: `SECURE6502_BUILD_UI` (por defecto `ON`; se omite sola si no hay Qt) y `SECURE6502_UI_QML` (por defecto `ON`).
* El ejecutable se crea con `add_executable` en lugar de `qt_add_executable`, para evitar el paso `qmlimportscan`, que falla cuando Qt está en una ruta con espacios y paréntesis (p. ej. `C:\Program Files (x86)`). Con ese tipo de ruta tampoco funciona el generador Ninja; usar **MinGW Makefiles** o, mejor, instalar Qt en `C:\Qt`.
* `Diagram.qml` se incrusta como recurso y, si no se encuentra, se carga desde la carpeta de fuentes.

> **Criterio de cierre (cumplido):** la interfaz ejecuta los escenarios de demostración y los 4 experimentos, mostrando en vivo registros, desensamblado, memoria, modo de privilegio y violaciones.

---

## 5. Fase Final: Experimentación, Artículo IEEE y Sustentación (Etapa 6)

**Objetivo:** generar evidencia experimental cuantitativa y cualitativa para el artículo final IEEE y la sustentación de 8–10 minutos.

### 5.1. Batería de experimentos comparativos
Ejecutar cada programa del catálogo (`src/examples/ExamplePrograms.cpp`) con `secure6502_cli` en **Modo Clásico (6502 original)** y **Modo Protegido (Secure6502)**:

1. **Experimento 1 — Corrupción de memoria del sistema:** un programa de usuario escribe sobre datos protegidos del supervisor (`$D000` en los escenarios actuales).
   * *Resultado esperado:* en 6502 clásico la escritura corrompe el dato; en Secure6502 la MPU bloquea el `STA` y el supervisor captura la infracción. Con la política `VECTOR` (escenario `VIOLATION_HANDLER`), el supervisor además registra la falta y el usuario retoma la ejecución en un punto de recuperación.
2. **Experimento 2 — Ejecución de datos (simulación de *buffer overflow* / NX):** un programa de usuario ejecuta `JMP` hacia un buffer de datos (`$0300`) sin permiso `X`.
   * *Resultado esperado:* en 6502 clásico ejecuta código arbitrario; en Secure6502 el `fetch()` es rechazado antes de decodificar el opcode.
3. **Experimento 3 — Lectura no autorizada de secretos del supervisor:** código de usuario intenta `LDA` sobre la región protegida (`$D010`).
   * *Resultado esperado:* bloqueo en `read()` y registro forense en `SecurityLogger`.
4. **Experimento 4 — Llamada legítima a servicios del sistema (`BRK` / `RTI`):** el usuario solicita mediante `BRK` que el supervisor escriba un dato en una zona protegida y retorne con `RTI`.
   * *Resultado esperado:* transición exitosa `USER → SUPERVISOR → USER` preservando integridad.

### 5.2. Métricas a recolectar
Todas las métricas de ciclos, bus y violaciones se obtienen con `secure6502_cli --csv`.

* Ciclos de CPU consumidos por cada experimento en ambos modos (`totalCycles()`).
* Tráfico del bus (`readCount()`, `writeCount()`, `fetchCount()`) y eventos del `SecurityLogger`.
* Resultado de cada experimento (memoria alterada o intacta, estado final del `Debugger`).
* Evidencia de corrección del núcleo: resultado del test de Klaus Dormann (instrucciones y ciclos ejecutados).
* Capturas de la interfaz Qt/QML durante cada experimento. Conjunto sugerido (velocidad baja, con el panel de arquitectura visible):
  1. Experimento 1 con Secure6502 activo y política `HALT`: bloqueo del `STA`, diagrama en rojo y evento registrado.
  2. Experimento 1 con Secure6502 apagado: `$D000` pasa de `$AA` a `$FF` en el visor de memoria.
  3. Experimento 1 con política `VECTOR`: el supervisor atiende la falta y el usuario retoma la ejecución.
  4. Experimentos 2 (NX) y 3 (lectura de secretos) bloqueados.
  5. Experimento 4 (`BRK`/`RTI`): el modo pasa por `USER → SUPERVISOR → USER`.

### 5.3. Entregables académicos finales
* **Artículo IEEE (formato doble columna + referencias APA):** ampliar la propuesta inicial con *Diseño e Implementación*, *Resultados Experimentales* (tablas comparativas de los 4 experimentos, capturas y métricas), *Conclusiones* y la **declaración obligatoria de uso de IA**.
* **Sustentación (8–10 minutos):** presentación de la arquitectura desacoplada y demostración en vivo de los experimentos 1 y 4 alternando el interruptor de `Secure6502`.

---

## 6. Flujo de Trabajo en Equipo (Git y Codespaces vs. Local)

| Etapa | Entorno recomendado | Rama Git sugerida | Responsable principal | Estado |
| :--- | :--- | :--- | :--- | :---: |
| **Frente A (Core 6502)** | GitHub Codespaces | `feature/cpu-core` | Miguel / Diego | ✅ |
| **Frente B (Memoria + Tests)** | GitHub Codespaces | `feature/memory-tests` | Compañero / Ambos | ✅ |
| **Etapa 4 (Extensión de seguridad)** | GitHub Codespaces | `feature/security-extension` | Diego Alejandro Rodríguez | ✅ |
| **Cierre de seguridad (política `VECTOR`)** | GitHub Codespaces | `feature/security-polish` | Ambos | ✅ |
| **Programas de ejemplo y CLI** | GitHub Codespaces | `feature/examples` | Ambos | ✅ |
| **Etapas 3 y 5 (Interfaz Qt/QML)** | Local (Qt Creator / CLion + Qt 6) | `feature/qt-ui` | Ambos (integración) | ✅ |
| **Etapa 6 (Experimentos + Paper)** | Local + Overleaf | `main` (vía merges verificados) | Ambos | ⏳ |

### Reglas rápidas de sincronización en Git
1. Antes de iniciar cualquier tarea nueva, actualizar `main`:
   ```bash
   git checkout main && git pull origin main
   ```
2. Crear siempre una rama descriptiva (`git checkout -b feature/nombre-tarea`).
3. No subir la carpeta `build/` (cubierta en `.gitignore`) ni la ROM de Klaus Dormann (`tests/roms/*.bin`).
4. Antes de hacer `git merge` hacia `main`, verificar que la compilación y las pruebas pasen sin errores (en `Debug`, para que los `assert` estén activos):
   ```bash
   cmake -B build -DCMAKE_BUILD_TYPE=Debug
   cmake --build build
   ctest --test-dir build --output-on-failure
   ```
   > En PowerShell 5.1 ejecuta los comandos por separado, ya que `&&` no está soportado.
