# Secure6502 — Roadmap Técnico y Guía de Implementación

> **Estado actual del proyecto:** **Frente A completado e integrado en `main`**. El núcleo (`Core`) del MOS 6502 NMOS cuenta con los 13 modos de direccionamiento, los 151 *opcodes* oficiales, manejo de pila y soporte para interrupciones (`BRK`, `RTI`, `IRQ`, `NMI`), totalmente desacoplado de interfaces gráficas y políticas de seguridad.

---

## Tabla de Contenidos
1. [Fase Actual: Frente B — Subsistema de Memoria y Validación Funcional (Etapa 2)](#1-fase-actual-frente-b--subsistema-de-memoria-y-validación-funcional-etapa-2)
2. [Siguiente Fase: Extensión de Seguridad Secure6502 (Etapa 4)](#2-siguiente-fase-extensión-de-seguridad-secure6502-etapa-4)
3. [Fase Visual: Interfaz Híbrida Qt Widgets + QML (Etapas 3 y 5)](#3-fase-visual-interfaz-híbrida-qt-widgets--qml-etapas-3-y-5)
4. [Fase Final: Experimentación, Artículo IEEE y Sustentación (Etapa 6)](#4-fase-final-experimentación-artículo-ieee-y-sustentación-etapa-6)
5. [Flujo de Trabajo en Equipo (Git y Codespaces vs. Local)](#5-flujo-de-trabajo-en-equipo-git-y-codespaces-vs-local)

---

## 1. Fase Actual: Frente B — Subsistema de Memoria y Validación Funcional (Etapa 2)

**Objetivo:** Dotar al sistema de memoria de capacidades reales (regiones RAM/ROM, carga de binarios) y certificar matemáticamente que los 151 *opcodes* del Frente A cumplen con la especificación original del MOS 6502 antes de añadir seguridad o gráficos.

**Rama recomendada:** `feature/memory-tests` (desarrollable 100% en GitHub Codespaces).

### 1.1. Evolución de `MemorySystem` (`include/memory/` y `src/memory/`)
Hasta ahora, `MemorySystem` es un arreglo plano de 64 KB donde cualquier dirección puede escribirse. Para soportar programas reales y pruebas de hardware:

1. **Atributos de región por página (`MemoryRegionType`):**
   * Dividir los 64 KB (`65536` bytes) en **256 páginas de 256 bytes** (`address >> 8`).
   * Definir `enum class MemoryRegionType { RAM, ROM, UNMAPPED }`.
   * Crear `setRegionType(uint16_t start_addr, uint16_t end_addr, MemoryRegionType type)`.
   * **Regla de hardware en `write(address, data)`:** Si la página destino está marcada como `ROM` o `UNMAPPED`, la escritura se ignora silenciosamente (comportamiento estándar del 6502 sin lanzar excepción de seguridad todavía).
2. **Cargador de programas y ROMs:**
   * `loadBytes(uint16_t start_addr, const std::vector<uint8_t>& data)`: carga vectores de bytes en memoria (ideal para pruebas unitarias).
   * `loadBinary(const std::string& filepath, uint16_t start_addr)`: lee archivos `.bin` compilados desde disco mediante `std::ifstream` en modo binario.
3. **Telemetría básica del bus:**
   * Contadores internos (`read_count_`, `write_count_`, `fetch_count_`) con un método `resetCounters()` para auditar cuántos ciclos de bus consume cada instrucción en las pruebas.

### 1.2. Configuración de Pruebas Automatizadas con `CTest`
Habilitar `enable_testing()` en `CMakeLists.txt` para ejecutar toda la batería de pruebas desde la terminal con `ctest --output-on-failure`.

Crear la siguiente estructura en `tests/`:
* **`tests/test_addressing.cpp`:**
  * Verificar *wrap-around* en página cero (`ZPX` / `ZPY`: `$FF + $02` debe resolver a `$0001`, nunca a `$0101`).
  * Verificar ciclo extra (`+1`) al cruzar frontera de página en `ABX`, `ABY` e `IZY`.
  * Verificar el *bug* clásico de hardware en `JMP ($30FF)` (lee el byte bajo de `$30FF` y el byte alto de `$3000`, sin incrementar la página).
* **`tests/test_alu_flags.cpp`:**
  * Verificar bandera de desbordamiento con signo `V` en `ADC` (`0x7F + 0x01 = 0x80` $\rightarrow$ `V=1, N=1, C=0`) y `SBC` (`0x80 - 0x01 = 0x7F` $\rightarrow$ `V=1, N=0, C=1`).
  * Verificar aritmética decimal BCD (`SED`): `0x09 + 0x01 = 0x10`, `0x99 + 0x01 = 0x00` con `C=1`, y restas BCD con `SBC`.
  * Verificar desplazamientos (`ASL`, `LSR`, `ROL`, `ROR`) tanto en acumulador (`ACC`) como en memoria (`ZP0`, `ABS`).
* **`tests/test_stack_interrupts.cpp`:**
  * Verificar `JSR` apilando `PC - 1` y `RTS` retomando en `PC + 1`.
  * Verificar `PHP` marcando bits `B` y `U` en `1`, y `PLP` ignorando el bit `B`.
  * Verificar que `IRQ` se ignora cuando `I=1`, mientras que `NMI` siempre se ejecuta saltando a `$FFFA–$FFFB`.

### 1.3. Certificación con el *6502 Functional Test* de Klaus Dormann
Esta es la prueba estándar de la industria para validar emuladores 6502:
1. Descargar el binario `6502_functional_test.bin` (65.536 bytes exactos) en `tests/roms/`.
2. Cargar los 64 KB completos como `RAM` (el test escribe código automodificable en memoria baja) y establecer `PC = 0x0400`.
3. Ejecutar `cpu.step()` en bucle detectando si el procesador entra en un bucle infinito sobre la misma instrucción (`prev_pc == current_pc`, es decir, `JMP *`):
   * **Éxito total:** Se detiene exactamente en **`PC = 0x3469`**. Esto garantiza que las 151 instrucciones y sus banderas funcionan sin errores.
   * **Fallo:** Se detiene en otra dirección; dicha dirección señala la instrucción exacta que falló.

> **Criterio de cierre del Frente B (Hito 2):** `ctest --output-on-failure` pasa al 100% y el test de Klaus Dormann alcanza `$3469`.

---

## 2. Siguiente Fase: Extensión de Seguridad Secure6502 (Etapa 4)

**Objetivo:** Construir el aporte central del proyecto: una capa experimental de seguridad que intercepta el bus de memoria para imponer modos de privilegio y permisos granulados (`R`, `W`, `X`) sin modificar el núcleo `CPU`.

**Rama recomendada:** `feature/security-extension` (desarrollable 100% en GitHub Codespaces).

### 2.1. Arquitectura de Intercepción (Patrón Decorator / Proxy sobre `IMemoryBus`)
Como `CPU` depende únicamente de la interfaz abstracta `IMemoryBus`, crearemos una clase **`SecureMemoryBus : public IMemoryBus`** que envuelve al `MemorySystem` físico:

```text
[ CPU 6502 ] ---> [ SecureMemoryBus (MPU + Privilegios) ] ---> [ MemorySystem (64 KB) ]
                           |
                           +---> ¿Violación? ---> [ SecurityLogger ] + [ ExceptionManager ]
```

* Si `security_enabled_ == false`: `SecureMemoryBus` reenvía `read()`, `write()` y `fetch()` directamente a `MemorySystem` (modo MOS 6502 clásico).
* Si `security_enabled_ == true`: antes de tocar `MemorySystem`, consulta al `PrivilegeManager` y a la `MemoryProtectionUnit` (MPU).

### 2.2. Componentes del Subsistema `src/security/`
1. **`PrivilegeManager`:**
   * Mantiene el modo actual: `PrivilegeMode::SUPERVISOR` (por defecto tras `reset()`) o `PrivilegeMode::USER`.
   * Administra una **pila de contexto de privilegios** para soportar llamadas al sistema e interrupciones anidadas sin corromper el estado.
2. **`MemoryProtectionUnit` (MPU):**
   * Divide el mapa de 64 KB en regiones configurables (ej. Código Supervisor `$E000–$FFFF`, Datos Supervisor `$0200–$03FF`, Código Usuario `$8000–$DFFF`, Datos Usuario `$0400–$7FFF`, Región Compartida `$0000–$00FF`).
   * Cada descriptor de región define máscaras de permisos independientes para `USER` y `SUPERVISOR`:
     * `R` (*Read*): requerido en `bus.read(addr)`.
     * `W` (*Write*): requerido en `bus.write(addr, val)`.
     * `X` (*Execute*): requerido en `bus.fetch(addr)` (impide ejecutar datos como código / protección tipo NX).
3. **`SecurityLogger`:**
   * Almacena un historial estructurado (`std::vector<SecurityEvent>`) con: ciclo de reloj, dirección involucrada, tipo de acceso (`FETCH`/`READ`/`WRITE`), modo de privilegio activo, `PC` de la instrucción infractora y motivo del rechazo.
4. **`ExceptionManager` y Transiciones Controladas (`BRK` / `RTI`):**
   * **Llamadas al sistema (*Syscalls*):** Cuando un programa en modo `USER` ejecuta `BRK` (`$00`), el controlador intercepta la transición, guarda el modo `USER`, cambia a `SUPERVISOR` y cede el control al vector `$FFFE–$FFFF`. Al finalizar la rutina del sistema con `RTI` (`$40`), se restaura el modo `USER`.
   * **Violación de seguridad:** Si una instrucción en `USER` intenta leer/escribir memoria del supervisor o ejecutar código desde una región sin permiso `X`, `SecureMemoryBus` **bloquea la operación** (la memoria no se altera), registra el evento en `SecurityLogger` y dispara una excepción de seguridad hacia un vector dedicado del supervisor (o detiene la ejecución según la política configurada).

> **Criterio de cierre de Etapa 4 (Hito 3):** Pruebas unitarias en `tests/test_security.cpp` demuestran que un mismo binario en modo `USER` corrompe datos del sistema cuando la seguridad está apagada, pero es bloqueado y atrapado por el supervisor cuando `Secure6502` está activo.

---

## 3. Fase Visual: Interfaz Híbrida Qt Widgets + QML (Etapas 3 y 5)

**Objetivo:** Construir un entorno visual interactivo de depuración y monitoreo arquitectónico que consuma el estado del motor C++ sin duplicar lógica de emulación.

> **Nota de entorno:** A partir de esta fase se requiere **Qt 6 (Widgets + Quick/QML)** instalado localmente en el computador (Windows/Linux/macOS) o mediante compilación local del repositorio, ya que GitHub Codespaces no ejecuta ventanas gráficas nativas de escritorio de forma directa.

### 3.1. Puente C++ $\leftrightarrow$ Interfaz (`EmulatorController`)
Crear una clase puente en `src/application/EmulatorController.cpp` (heredando de `QObject`) que:
* Contiene las instancias de `MemorySystem`, `SecureMemoryBus`, `CPU` y `Debugger`.
* Expone propiedades y señales (`Q_PROPERTY`, `signals`, `slots`) para los controles de ejecución (`run()`, `pause()`, `stepInstruction()`, `reset()`, `toggleSecurity(bool)`).
* Utiliza un `QTimer` desacoplado para ejecutar lotes de instrucciones a velocidad configurable y emitir una señal `stateUpdated()` a una tasa constante (ej. 30–60 FPS) para no saturar la interfaz.

### 3.2. Componentes Gráficos (`ui/`)
1. **Estructura Principal en Qt Widgets (`QMainWindow` + `QDockWidget`):**
   * **Barra de herramientas:** Botones `Run`, `Pause`, `Step`, `Reset`, selector de velocidad y interruptor `Secure6502 ON/OFF`.
   * **Panel de Registros (`CPU Viewer`):** Visualización en hexadecimal y binario de `A`, `X`, `Y`, `SP`, `PC` y cada bandera individual del registro `P` (`N V - B D I Z C`).
   * **Desensamblador en vivo (`Disassembly`):** Decodifica instrucciones alrededor de `PC` leyendo directamente la tabla `cpu.getLookupTable()` construida en el Frente A.
   * **Visor Hexadecimal (`Memory Viewer`):** Tabla paginada de los 64 KB con código de colores según el tipo de región (RAM, ROM, Usuario, Supervisor).
   * **Consola de Auditoría (`Security Events`):** Tabla conectada al `SecurityLogger` mostrando alertas en rojo ante cualquier infracción.
2. **Visualización Animada en Qt Quick / QML (`QQuickWidget`):**
   * Diagrama de bloques interactivo del procesador: muestra el flujo de datos entre la `CPU`, el `MemoryBus`, la `MPU` y la `Memoria`.
   * Indicador visual dinámico del anillo activo (`USER` en verde/azul vs. `SUPERVISOR` en ámbar/rojo) y animación de bloqueo cuando la MPU rechaza un acceso ilegal.

---

## 4. Fase Final: Experimentación, Artículo IEEE y Sustentación (Etapa 6)

**Objetivo:** Generar evidencia experimental cuantitativa y cualitativa para el artículo final IEEE y la sustentación de 8–10 minutos.

### 4.1. Batería de Experimentos Comparativos (`programs/examples/`)
Escribir 4 programas en ensamblador 6502 y ejecutar cada uno en **Modo Clásico (6502 original)** vs. **Modo Protegido (Secure6502)**:

1. **Experimento 1 — Corrupción de Memoria del Sistema:** Un programa de usuario con un puntero desbordado escribe sobre la zona de variables del monitor (`$0200`) y los vectores de interrupción (`$FFFE`).
   * *Resultado esperado:* En 6502 clásico el sistema colapsa; en Secure6502 la MPU bloquea el `STA` y el supervisor captura la infracción.
2. **Experimento 2 — Ejecución de Datos (Simulación de Buffer Overflow / NX):** Un programa de usuario intenta saltar (`JMP`) hacia un buffer de datos de entrada (`$0450`) que no tiene permiso `X`.
   * *Resultado esperado:* En 6502 clásico ejecuta código arbitrario; en Secure6502 el ciclo `fetch()` es rechazado antes de decodificar el opcode.
3. **Experimento 3 — Lectura no autorizada de secretos del Supervisor:** Código de usuario intenta leer (`LDA`) claves almacenadas en la región protegida del supervisor.
   * *Resultado esperado:* Bloqueo en `read()` y registro forense en `SecurityLogger`.
4. **Experimento 4 — Llamada legítima a servicios del sistema (`BRK` / `RTI`):** Código de usuario solicita mediante `BRK` que el supervisor escriba un dato en una zona protegida y retorne limpiamente con `RTI`.
   * *Resultado esperado:* Transición exitosa `USER` $\rightarrow$ `SUPERVISOR` $\rightarrow$ `USER` preservando integridad.

### 4.2. Entregables Académicos Finales
* **Artículo IEEE (Formato doble columna + referencias APA):**
  * Ampliar la propuesta inicial con las secciones de *Diseño e Implementación*, *Resultados Experimentales* (tablas comparativas de los 4 experimentos, capturas de la interfaz Qt/QML y métricas de ciclos/latencia), *Conclusiones* y *Declaración obligatoria de uso de IA*.
* **Sustentación (8–10 minutos):**
  * Presentación concisa de la arquitectura desacoplada y demostración en vivo ejecutando los experimentos 1 y 4 alternando el interruptor de `Secure6502`.

---

## 5. Flujo de Trabajo en Equipo (Git y Codespaces vs. Local)

| Etapa | Entorno Recomendado | Rama Git sugerida | Responsable Principal |
| :--- | :--- | :--- | :--- |
| **Frente A (Core 6502)** | GitHub Codespaces | `feature/cpu-core` *(Completado)* | Miguel / Diego |
| **Frente B (Memoria + Tests)** | GitHub Codespaces | `feature/memory-tests` | Compañero / Ambos |
| **Etapa 4 (Extensión Seguridad)** | GitHub Codespaces | `feature/security-extension` | Diego Alejandro Rodríguez |
| **Etapas 3 y 5 (Interfaz Qt/QML)** | Local (Qt Creator / CLion + Qt 6) | `feature/qt-ui` | Ambos (integración) |
| **Etapa 6 (Experimentos + Paper)** | Local + Overleaf | `main` (vía merges verificados) | Ambos |

### Reglas rápidas de sincronización en Git
1. Antes de iniciar cualquier tarea nueva, actualizar `main`:
   ```bash
   git checkout main && git pull origin main
   ```
2. Crear siempre una rama descriptiva (`git checkout -b feature/nombre-tarea`).
3. Nunca subir la carpeta `build/` (ya cubierta en `.gitignore`).
4. Antes de hacer `git merge` hacia `main`, verificar que `cmake --build build && ctest --test-dir build --output-on-failure` pase sin errores.
