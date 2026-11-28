# VOX DMNT — cadena vocal (VST3, Windows 64 bits, FL Studio)

Un solo plugin con: AUTOTUNE → COMPRESOR → CHORUS → DELAY → REVERB → LIMITER, más Input / Output / Mix.
Cada módulo se enciende y apaga con su LED (o con su pestaña arriba).

## Controles
- **AUTOTUNE**: Mode (CLASSIC = tonalidad elegida · AUTO = aprende la tonalidad cantando · CHROMA = cualquier semitono), Key, Scale
  (mayor, menor, pentatónica menor, pentatónica mayor), Retune Speed (ms; 1 ms = efecto duro), Flex-Tune (cuánto se corrige),
  Humanize (deja respirar las notas largas y el vibrato), Shift (±12 st). El gráfico muestra tu tono y el corregido, y la nota objetivo.
- **DELAY**: Time en compases según el tempo de FL (1/16, 1/8T, 1/8, 1/8D, 1/4, 1/4D, 1/2, 1 BAR), Feedback (las repeticiones se apagan), Mix.
- **REVERB**: Size (0.5 a 10 s), Damp, Mix. Pre-delay fijo en 1/32 de negra (≈ 51 ms a 140 BPM).
- **CHORUS**: Rate, Depth, Mix. **COMPRESOR**: Threshold, Ratio, Make Up. **LIMITER**: techo en -1 dB.
- **Presets** (Default, Lil Uzi Vert, Travis Scott, Drake): aproximaciones de estilo, no las cadenas reales de esos artistas.
  Cambian todo menos Key y Scale. Guardar/cargar tus propios presets con los íconos de disquete y carpeta (archivos .vdmnt).
- Ventana redimensionable (arrastrando una esquina).

Latencia ≈ 21 ms (FL Studio la compensa). Sin AVX2, runtime estático: apto para un i5-3330.

## Compilar (GitHub, sin instalar nada)
1. Subí TODO el contenido de esta carpeta al repositorio (incluida `assets`, `Source` y `.github`).
2. Pestaña Actions → "Build VOX DMNT (Windows VST3)" → Run workflow (corre solo al subir).
3. Bajá el artefacto `VOX-DMNT-VST3-Windows` y copiá `VOX DMNT.vst3` a `C:\Program Files\Common Files\VST3\` (con FL cerrado).
4. FL Studio: Options > Manage plugins > Find installed plugins.

## Pruebas del DSP (opcional)
`g++ -O2 -std=c++17 tests/test_dsp.cpp -o t && ./t`
