# VOX DMNT — cadena vocal completa (VST3, Windows 64 bits, FL Studio)

Un solo plugin con la cadena de 9 módulos, en este orden. Cada módulo tiene su botón de encendido (círculo arriba a la derecha).

| # | Módulo | Controles |
|---|--------|-----------|
| 1 | TUNE | Key, Scale (Chromatic/Major/Minor), Speed (0% suave … 100% efecto marcado), Amount, Shift (±12 st) |
| 2 | GATE | Thresh, Release |
| 3 | EQ | Low Cut, Mud (-9…0 dB @350 Hz), Air (shelf @10 kHz) |
| 4 | COMP | Thresh, Ratio, Gain (makeup) |
| 5 | DE-ESS | Freq, Amount |
| 6 | DRIVE | Drive, Tone |
| 7 | DOUBLE / DELAY | Double, Time, Feedback, Delay (mix) — delay ping-pong |
| 8 | VERB | Decay (por defecto 4.11 s), Pre-Delay (51 ms), Mix (51%) |
| 9 | LIMIT | Ceiling, Gain (empuja la señal hacia el limiter) |

- Latencia fija ≈ 21 ms (FL Studio la compensa solo). El detector de tono necesita voz limpia/monofónica.
- Sin AVX2, runtime estático: apto para i5-3330 sin instalar nada extra. Uso de CPU medido en pruebas: ~3% de un núcleo moderno.
- Para Tune con efecto "marcado": Speed 100%, elegí Key y Scale de tu beat.

## Compilar (sin instalar nada en tu PC)
1. Creá un repo en GitHub y subí todo el contenido de esta carpeta.
2. Pestaña Actions → "Build VOX DMNT" → Run workflow (corre solo al subir).
3. Descargá el artefacto `VOX-DMNT-VST3-Windows` (~5 min).
4. Copiá `VOX DMNT.vst3` a `C:\Program Files\Common Files\VST3\`.
5. FL Studio: Options > Manage plugins > Find installed plugins. Aparece en Plugin database > Installed > Effects.

## Pruebas del DSP (opcional, Linux/Mac/Windows con g++)
`g++ -O2 -std=c++17 tests/test_dsp.cpp -o t && ./t`
