# Liberty SFZ Reborn

Instrument virtuel de Liberty Music Software. Version de développement 0.1.0, JUCE et C++17.

[Compilations et téléchargements](https://github.com/BSM1973/Liberty-SFZ-Reborn/actions/workflows/build.yml)

## Prise en main

1. Ouvrir Standalone ou charger l’instrument sur une piste MIDI. Les paquets de développement sont non signés et non notarisés. macOS propose AU, VST3 et Standalone. Windows propose VST3 et Standalone.
2. Sélectionner un son à gauche et cliquer sur le clavier. Les cinq sons de démonstration sont synthétisés. Le nom des instruments et leur habillage reprennent les cinq captures fournies.
3. Déposer un fichier .sfz ou cliquer sur **Add SFZ reference**. Conserver les échantillons associés à leur emplacement relatif. Pour un essai, récupérer le dossier [Examples](Examples) complet et ouvrir GlassKeys.sfz. Jouer le do central doucement puis fort. Le numéro de région doit changer.
4. Glisser les potentiomètres verticalement, maintenir Maj pour affiner et double-cliquer pour réinitialiser. La hauteur du clic sur le clavier détermine la vélocité. Les flèches près du nom de l’instrument parcourent la bibliothèque. La molette de la souris fait défiler la liste.
5. Les projets mémorisent les chemins absolus, favoris, commandes et routages. Ils ne contiennent pas les échantillons. Sur un autre ordinateur, recharger le SFZ si nécessaire.

| Page | Fonctions |
| --- | --- |
| Play | Préécoute, ADSR, filtre stéréo global LP24, LP12, HP12 ou BP12 |
| Sample Lab | Agrandissement, début et fin en pourcentage, fondu final, transposition, lecture inversée, boucle et lecture unique. La découpe prend effet à la prochaine note |
| Modulation | LFO, formes, phase, lissage et quatre routages bipolaires. Le dernier emplacement de voix actif pilote les destinations globales Cutoff et Texture |
| Performance | Courbe de vélocité, pression globale, plage de pitch bend, 1 à 64 voix, glide et legato monophonique |
| FX Rack | Saturation, délai et réverbération. Les flèches changent l’ordre des traitements |

Character agit sur la fréquence du filtre, Motion sur le vibrato, Space sur le mélange de la réverbération et Texture sur la saturation avant le rack. Les graphes de filtre et d’enveloppe sont schématiques. Le clavier reçoit les notes des 16 canaux MIDI. CC1 contrôle la modulation et CC64 la pédale.

## Périmètre SFZ

Lecture en mémoire, avec un plafond de 256 millions de valeurs audio décodées par banque. Utiliser de préférence des WAV mono ou stéréo. Les fichiers identiques référencés par le même chemin sont partagés.

Prise en charge partielle des sections control, global, master, group et region. Opcodes implémentés dans [Bank.h](Source/Bank.h) : default_path, sample, key, lokey, hikey, pitch_keycenter, lovel, hivel, volume, pan, transpose, tune, offset, end, loop_mode, loop_start, loop_end.

Les autres opcodes sont ignorés. Les inclusions sont refusées. Les scripts, séquences round robin, déclenchements au relâchement, les enveloppes propres aux régions et les articulations complexes peuvent donc produire un rendu incorrect. Pas de streaming disque. Le chargement est asynchrone, attendre READY avant de lancer un rendu.

## Compilation

Prévoir CMake 3.22 ou ultérieur, Git, Xcode ou Visual Studio 2022 avec C++. CMake récupère JUCE 8.0.6 au premier lancement.

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
~~~

Les produits se trouvent dans build/Reborn_artefacts/Release. Pour compiler uniquement les tests du moteur, ajouter -DTEST_ONLY=ON à la configuration.
