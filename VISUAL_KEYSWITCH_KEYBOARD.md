# Liberty SFZ Reborn 0.10.2 — clavier visuel de Keyswitches

Le clavier existant conserve ses trois octaves visibles, ses boutons
d'octave et son routage MIDI. Les notes 0 à 127 sont accessibles.

- Ambre : commande assignée.
- Cyan : sélection persistante réelle d'une plage SFZ.
- Violet : condition de note maintenue, relâchée ou précédente ; une touche
  momentanée effectivement maintenue est mise en évidence.
- Gris : touche réservée sans condition d'articulation associée.

Les touches non réservées conservent leur aspect et leur fonction musicale :
une condition SFZ sur une telle note est signalée par un marqueur, sans la
transformer en commande. Une note précédente n'est jamais réservée pour ce
seul motif. La pédale CC64 ne prolonge pas l'état visuel d'une commande
momentanée.

L'état sélectionné tient compte des plages indépendantes et de toutes les
couches chargées. Le moteur publie un instantané atomique de deux masques de
128 bits, sans verrou ni allocation dans le callback audio. Le chargement,
la réinitialisation et le traitement MIDI rafraîchissent cet état.

Les noms proviennent de la banque SFZ. Les noms trop longs sont remplacés
sur la touche par sa note ; le survol affiche les détails et les labels
non ambigus par couche dans la bande au-dessus du clavier. Les labels
conflictuels utilisent la note comme repli. Aucun nom de son n'est inventé.

La souris et le clavier MIDI utilisent le même chemin MIDI déjà testé ;
ils ne modifient pas directement la sélection. Le mode de jeu, la
transposition, l'arpégiateur et les banques existantes ne sont pas modifiés.

## Tests

- `KeyboardSwitch` : plages indépendantes, notes 0 et 127, couches,
  trous de plage, relâchement avec sustain, conditions jouables et reset.
- `KeyboardUI` : capture graphique native, couleurs des touches blanches
  et noires, clic souris, réception MIDI, sélection par couche et retour
  à la sélection initiale après panic.
