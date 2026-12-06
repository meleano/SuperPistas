# SuperPistas

Juego de carreras arcade de precisión para Android inspirado en **Trackmania** y **Hot Wheels Unlimited**, construido íntegramente en **C++20 nativo + OpenGL ES 3.0/3.2 + AAudio** con motor PBR, física determinista a 120 Hz, 10 circuitos y editor táctil modular.

## Características principales

- **Motor gráfico PBR nativo (OpenGL ES 3.0–3.2)**:
  - Sombreado Cook-Torrance GGX con *clearcoat* automotriz, mapas normales/ARM procedurales, sombras PCF 9-tap, cúpula atmosférica, *bloom* HDR y *tonemapping* ACES.
  - Preajustes de calidad en vivo (`MED`, `HIGH`, `ULTRA`) y sistema de partículas HDR aditivas (escape turbo, humo de drift, chispas y portales).
- **Física arcade determinista a 120 Hz**:
  - Suspensión por *raycast* en 4 ruedas, colisión BVH anti-túnel con *substepping*, *drift* por toque de freno, *airbrake* en saltos, adherencia en loops verticales 360° y *wallrides* de 62°, y superficies de asfalto, turbo y hielo.
- **Audio procedural en tiempo real (AAudio)**:
  - Sintetizador estéreo nativo (motor por RPM/marchas, viento, chirrido de drift y efectos de turbo, checkpoint, meta, aterrizaje e impacto) con recuperación automática ante desconexión de ruta de audio.
- **10 circuitos (progresión completa)**:
  - `01 TUTORIAL 1 - CURVAS`, `02 TUTORIAL 2 - TURBO`, `03 ESTADIO SOL 01`, `04 SERPENTIN PERALTADO`, `05 PISTA DE HIELO`, `06 MONTANA RUSA` (con puente elevado a +14 m), `07 DOBLE WALLRIDE`, `08 MEGA LOOP EXTREMO`, `09 GRAN FINAL EXTREMO` y `10 MI PISTA (EDITOR)`.
- **Editor de pistas táctil modular (16 piezas + cierre de circuito)**:
  - Encaje automático (*snap*) en 3D con cámara orbital táctil, botón **`CIRCUITO`** con planificador híbrido $C^1$ que cierra la pista con el origen en circuitos de **3 vueltas**, prueba instantánea, guardado local, **validación oficial de medalla de Autor** y **compartir / importar pistas** mediante códigos compactos `SP1:...` con el menú nativo de compartir y portapapeles de Android.
- **Fantasmas PB, récords persistentes y progresión**:
  - Grabación y reproducción interpolada del fantasma holográfico de tu mejor tiempo en cada circuito, medallas persistentes (`BRONCE`, `PLATA`, `ORO`, `AUTOR`) y **5 pinturas metálicas desbloqueables** según puntos de medalla.
- **Controles adaptables**:
  - 4 modos de dirección en vivo (`2P+GIRO`, `INCLINAR`, `2 PULG`, `BOTONES`), acelerador automático opcional, freno progresivo, pausa, mando Bluetooth y teclado.

## Compilación (Android Studio / CLI)

Alineado con **Android Studio 2026.2.2** (`AGP 9.5.3`, `Gradle 9.6.0`, `NDK 28.2.13676358`, `CMake 3.22.1`, `compileSdk 35`, `minSdk 26`, ABIs `arm64-v8a` y `x86_64`).

```powershell
# Compilar Debug
.\gradlew.bat assembleDebug

# Compilar Release firmado (-O3)
.\gradlew.bat assembleRelease
```
