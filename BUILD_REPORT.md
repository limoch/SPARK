# Build & Test Report

## Проверено в доступной среде
- `pixel_to_geometry.py`, `geometry_studio.py` и Studio launcher: Python `py_compile` — PASS.
- `tests/run_host_tests.sh`: PASS (MorphRenderer interruption, FaceEngine, Behavior, sketch syntax, XiaoZhi bridge syntax, converter modules).
- PNG test image → C++ pose header: PASS (изображение преобразовано в 3 геометрических слоя по 48 точек).
- Generated pose header + AssetRegistry: host C++ compile — PASS.
- MorphRenderer host smoke test (setImmediate, morphTo, update): PASS; scene renderer now clears only the union of previous/current geometry bounds after the initial full clear.
- Morph interruption regression test (morph A→B, interrupt at mid-point, morph to C without returning to A): PASS.
- Converter export directly into `Generated/` and automatic `AssetRegistry.h` registration: PASS; generated header compiled and was then removed from the default registry as a test fixture.
- FaceEngine host smoke test с заглушками Arduino/Arduino_GFX: PASS.
- StarboyBehavior.cpp host compile с заглушками Arduino/Wire: PASS.
- FFat в `STARBOY.ino` монтируется через `FFat.begin(false, ...)`; форматирование при старте не вызывается.

## Не проверено
- Полная компиляция `STARBOY.ino` с реальным ESP32 Arduino Core и Arduino_GFX: в среде нет `arduino-cli`/PlatformIO и установленных board packages.
- Реальная работа GC9A01, QMI8658, light sleep и потребление памяти на Waveshare board.
- Фактический FPS и SPI transfer time на устройстве.
- Реальная плавность cross-morph на GC9A01 и фактическая скорость SPI на плате.

## Известные риски/доработки
- Слои между позами сопоставляются эвристически по центру, площади и цвету. Конвертер не знает семантику деталей, поэтому сложные пары поз требуют визуальной проверки.
- Большие контуры могут потребовать оптимизации scanline rasterizer для 60 FPS.
- В проекте оставлен `XiaoZhiBridge` как исходная заглушка/мост, AI-диалог не заявляется работающим.
- ADC/charger pins остаются выключенными значением -1 в Config.h.

Статус: host-level components checked; hardware firmware build pending.
