# v0.10.9 — Final Articulation Compatibility & Regression

## Périmètre

Qualification logicielle de la chaîne SFZ native (v0.10.0 à v0.10.8),
sans changement du DSP, des identifiants de paramètres, des banques ou samples,
du format d'export v1/v2 ou de l'interface existante.

- 4 couches, 16 slots par couche, 4 fréquences (44,1/48/96/192 kHz),
  5 tailles de rendu (32/64/127/512/1024) : 1 280 cas déterministes.
- Comparaison des échantillons audio synthétiques avec le déclenchement
  par touches SFZ physiques équivalentes ; tolérance absolue 1e-6.
- Contrôle des voix attendues, de l'absence de notes artificielles et de
  la conservation du snapshot de release après changement de slot, pédale incluse.
- Export/import v1 et v2 déterministe ; rejet des conflits CC et des
  maps malformées sans modification des autres couches.
- Saturation, FIFO et commandes de banque obsolètes.
- Rappel des sessions/presets existants : les slots simples sans enfant
  restent lisibles. Un slot XML dupliqué, une cible supplémentaire invalide
  ou une valeur non entière est ignoré ; les autres slots restent disponibles.
  Une valeur d'automatisation hors limites ou malformée revient à zéro.
- Les tests existants de détection, clavier, édition, MIDI Learn, gestionnaire,
  automation, exports et rappel restent actifs.

## Qualification restante

Les comparaisons automatiques utilisent des samples synthétiques et des
banques de test incluses ; elles ne certifient pas toutes les banques SFZ
tierces, ni la latence physique. Les formats Logic Pro, Cubase, Reaticulate
et l'automatisation réelle doivent être vérifiés dans les hôtes cibles.
Les builds natifs doivent terminer verts avant l'étape suivante.
Aucune notarisation ou diffusion commerciale à cette étape.
