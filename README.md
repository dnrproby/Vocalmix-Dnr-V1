# Vocalmix Dnr V1

VST3 (Windows y macOS) y AU (macOS). JUCE 8.0.4, C++17.

## Compilar en la nube (GitHub Actions, sin instalar nada)
1. Crea un repositorio nuevo (o una rama limpia) y sube TODO el contenido de esta carpeta,
   con `CMakeLists.txt` en la raiz.
2. Comprueba que existe `.github/workflows/build.yml`. Si al arrastrar archivos no se subio
   la carpeta oculta, usa "Add file > Create new file", escribe esa ruta y pega el contenido.
3. Pestana Actions > "Build Vocalmix Dnr" > espera a que terminen Windows y macOS.
4. Descarga los artefactos `VocalmixDnr-Windows` y `VocalmixDnr-macOS`.

## Compilar en tu equipo
Windows (Visual Studio 2022 con C++, CMake, Git):

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release

macOS (Xcode, CMake, Git):

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Resultado en `build/VocalmixDnr_artefacts/Release/`.

## Instalar
- Windows VST3: copiar la carpeta `.vst3` a `C:\Program Files\Common Files\VST3`
- macOS VST3: `~/Library/Audio/Plug-Ins/VST3`
- macOS AU: `~/Library/Audio/Plug-Ins/Components`
- macOS, plugin descargado sin firmar: `xattr -cr "ruta/al/plugin"`

En FL Studio: Options > Manage plugins > Find installed plugins.

## Uso
Elige un efecto (tarjeta), dibuja un area sobre la onda y dale play en el DAW (TO DAW activo)
o pulsa PLAY con el DAW parado. La linea de tiempo son 4 compases; LOOP los repite.
La onda se rellena mientras entra audio.

## Prueba del motor DSP (sin JUCE)
    g++ -std=c++17 -O2 tests/dsp_test.cpp -o dsp_test && ./dsp_test

## Licencia
JUCE tiene licencia doble (AGPLv3 o comercial). Revisala antes de distribuir el plugin.
