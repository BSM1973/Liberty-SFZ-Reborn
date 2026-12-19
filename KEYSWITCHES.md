# Liberty SFZ Reborn 0.10.0 — moteur natif de Keyswitches

Le moteur intégré lit les changements d'articulation SFZ sans dépendance à un lecteur externe.
Les banques existantes sans plage déclarée conservent leurs touches de commande historiques.

## Exemple

```sfz
<global> sw_lokey=12 sw_hikey=16 sw_default=12 lokey=48 hikey=84
<group> sw_last=12 sw_label=Sustain
<region> sample=Sustain.wav pitch_keycenter=60
<group> sw_last=14 sw_label=Staccato
<region> sample=Staccato.wav pitch_keycenter=60
<group> sw_last=16 sw_label=Pizzicato
<region> sample=Pizzicato.wav pitch_keycenter=60
```

Les samples doivent correspondre à de véritables articulations. Ils sont chargés
de la même manière que ceux des banques précédentes.

- `sw_lokey` / `sw_hikey` : plage inclusive de sélection persistante. Une note
  sans articulation dans cette plage désélectionne les régions conditionnées
  par `sw_last` de la plage.
- `sw_last` : sélection conservée après relâchement.
- `sw_default` : sélection initiale au chargement ou à la réinitialisation.
- `sw_down` / `sw_up` : états momentanés (touche maintenue / relâchée).
- `sw_previous` : note du dernier Note On reçu par le moteur avant la note
  courante, y compris les commandes. Elle n'est pas réservée automatiquement.
- `sw_label` : nom fourni par la banque.

Les notes MIDI numériques et les noms SFZ (C4 = MIDI 60) sont acceptés.
Les plages doivent déclarer leurs deux limites ; une plage inversée ou une
sélection persistante hors plage est rejetée. Les plages distinctes sont
indépendantes (jusqu'à 128 par banque). Les plages qui se chevauchent réagissent
toutes à une touche commune. La dernière valeur de `sw_default` déclarée pour
une même plage l'emporte.

Les sélections persistantes et la note précédente sont mémorisées à l'attaque
pour les régions de relâchement, y compris avec la pédale de sustain.
Les opcodes momentanés continuent à consulter l'état des touches au
déclenchement. Hors plage déclarée, une commande momentanée peut aussi être
une note jouable. Sans plage, les commandes explicitement nommées restent
réservées comme dans la version précédente.

Le clavier et les outils MIDI existants utilisent les touches réservées :
elles ne sont pas harmonisées ni transformées en arpège. Le moteur ne crée
aucun sample supplémentaire. L'affichage détaillé par articulation et
l'éditeur de Keyswitches sont hors périmètre de cette version.

## Qualification

Le test CTest `Keyswitch` vérifie les plages, l'héritage, les valeurs par défaut,
les labels, les commandes sans son, les conditions momentanées, la note
précédente, la compatibilité historique, la pédale et les outils MIDI.
Les tests existants restent activés.
