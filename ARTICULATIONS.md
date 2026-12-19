# Liberty SFZ Reborn 0.10.1 — détection automatique des articulations

Au chargement d'une banque, le moteur recense les conditions d'articulation
effectivement présentes dans les régions SFZ après résolution de l'héritage,
des fichiers inclus et des définitions. Il ne modifie ni les régions jouées,
ni les samples, ni le traitement MIDI.

- Une entrée de catalogue associe une combinaison de `sw_last`, `sw_down`,
  `sw_up`, `sw_previous` et, pour `sw_last`, sa plage de sélection.
- Les régions partageant exactement les mêmes conditions sont regroupées,
  y compris les couches de vélocité, les round robins et les relâchements.
- Les noms `sw_label` sont conservés sans traduction ni modification.
  Les conflits sont conservés sous forme de labels distincts, sans écrasement.
- Sans nom explicite univoque, le libellé généré indique le type de condition
  et la note SFZ (C4 = MIDI 60) avec numéro MIDI. Aucun nom d'articulation
  musicale n'est supposé à partir d'un fichier audio.
- Le catalogue conserve la sélection initiale, le nombre de régions,
  les déclencheurs d'attaque/relâchement et les bornes de tessiture. Une
  sélection persistante par défaut ne signifie pas que les conditions
  momentanées ou de note précédente sont déjà satisfaites.
- Les touches réservées sans région associée ne sont pas comptées comme
  articulations. Les banques sans condition d'articulation restent intactes.

Le pied de l'interface indique le nombre d'entrées détectées et, lorsqu'une
sélection persistante existe, son nom ou sa note en cas d'ambiguïté. Ce
libellé est calculé au chargement ; il ne s'agit pas encore d'un gestionnaire
graphique de toutes les articulations actives.

Le test CTest `Articulation` couvre les banques d'exemple réelles, les
doublons, les labels, les plages indépendantes, les valeurs par défaut, les
combinaisons de conditions et le comportement de repli.
