# Secure6502

Emulador del microprocesador MOS 6502 (NMOS) en C++20 con interfaz híbrida Qt Widgets + QML y una extensión experimental de aislamiento de memoria y modos de privilegio (`USER` / `SUPERVISOR`).

## Compilación rápida (Núcleo CLI)

```bash
cmake -B build
cmake --build build
./build/secure6502_cli
