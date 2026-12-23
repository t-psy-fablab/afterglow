# Afterglow

Afterglow est un synthétiseur VST3 64 bits de **Home Made Audio**. Une seule instance peut jouer 16 parties sur des canaux MIDI distincts et les router vers 16 sorties stéréo, séparément ou par groupes.

La version actuelle est **0.14.0**. Elle comprend 100 sons d’usine, une bibliothèque de sons utilisateur, des favoris colorés, des démos MIDI et un rack d’effets avec délai synchronisable.

## Compiler sous Windows

Installer Git, CMake 3.22 ou ultérieur et Visual Studio 2022 avec les outils C++ pour le bureau. CMake récupère JUCE 8.0.12 et applique le correctif de rendu logiciel d’Afterglow.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target Afterglow_VST3 AfterglowCheck
.\build\Release\AfterglowCheck.exe --routing-check
.\build\Release\AfterglowCheck.exe --tempo-check
.\build\Release\AfterglowCheck.exe --state-check
```

Le dossier complet `build/Afterglow_artefacts/Release/VST3/Afterglow.vst3` est le plug-in à installer.

## Utiliser plusieurs sorties

Activer les sorties voulues dans le mélangeur du DAW. Dans Afterglow, sélectionner le canal MIDI, puis sa destination dans **Master / Part**. Plusieurs canaux MIDI peuvent partager une sortie. Les projets existants utilisent la sortie principale par défaut.

## Crédits et licence

- Mathias Guerre — direction du projet, création sonore et validation.
- OpenAI Codex — assistance au développement et à la conception DSP. Illustrations générées avec OpenAI ImageGen.
- Les modes Bloom proviennent de Stereo Bloom Lab, inspiré par le DSM & Humboldt Simplifier DLX.

Licence du projet [GNU AGPL v3](LICENSE). JUCE est utilisé sous AGPL v3. Le SDK VST3 de Steinberg inclus dans JUCE est sous licence MIT. Les notices des dépendances sont fournies dans leurs sources.
