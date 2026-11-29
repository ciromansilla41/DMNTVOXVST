# VOX DMNT v4 — cadena vocal completa (VST3, Windows 64 bits, FL Studio)

Un solo plugin con esta cadena, en este orden:
**Noise Remover → Autotune → R-Vox → EQ → Compresor → De-Esser → Air/Fresh → Doubler → Chorus → Delay → Reverb → Mix → Limiter**.
Cada módulo se enciende/apaga con su LED. Pestañas: AUTOTUNE | CLEAN | EQ | DYNAMICS. A la derecha: DOUBLER, CHORUS, DELAY, REVERB.

## Qué hace cada módulo
- **Noise Remover**: quita ruido de fondo (soplido, ventilador, cuarto) con análisis espectral; Reduction y Sensitivity.
- **Autotune**: Mode (CLASSIC / AUTO / CHROMA), Key, Scale, Retune Speed, Flex-Tune, Humanize, Shift. Gráfico de tono.
- **R-Vox**: compresor + gate de una perilla cada uno (Comp / Gate), al estilo R-Vox.
- **De-Esser**: baja las "s" (Frequency, Amount) sin tocar el resto de la voz.
- **EQ**: Low Cut, Low, Body (cuerpo/barro), Presence. **Air / Fresh**: brillo suave en agudos y frescura.
- **Compresor**: Threshold, Ratio, Attack, Release, Make Up y Mix paralelo.
- **Doubler**: doble de voz estéreo (Spread, Width, Mix). **Chorus**: Rate, Depth, Mix.
- **Delay**: Time en compases según el tempo de FL (1/16 … 1 BAR), Feedback (repeticiones que se apagan), Mix.
- **Reverb**: Size (0.5 a 10 s), Damp, Mix; pre-delay en 1/32 de negra.
- **Limiter**: Limit Gain y Ceiling (techo); nunca pasa del techo.
- **Presets**: Default, Clean Vocal, Lil Uzi Vert, Travis Scott, Drake (aproximaciones de estilo, no las cadenas reales). No tocan Key ni Scale.
  Guardá/cargá los tuyos con los íconos (archivos .vdmnt).

Latencia total ≈ 24 ms (FL la compensa sola). Sin AVX2, runtime estático: apto para i5-3330 (uso medido ≈ 4 % de un núcleo).

## Compilar (GitHub, sin instalar nada)
1. Subí TODO el contenido de esta carpeta al repositorio (incluida `assets`, `Source` y `.github`).
2. Pestaña Actions → "Build VOX DMNT (Windows VST3)" → Run workflow (corre solo al subir).
3. Bajá el artefacto `VOX-DMNT-VST3-Windows` y copiá `VOX DMNT.vst3` a `C:\Program Files\Common Files\VST3\` (con FL cerrado).
4. FL Studio: Options > Manage plugins > Find installed plugins.

## Pruebas del DSP (opcional)
`g++ -O2 -std=c++17 tests/test_dsp.cpp -o t && ./t` y `tests/test_fx.cpp`
