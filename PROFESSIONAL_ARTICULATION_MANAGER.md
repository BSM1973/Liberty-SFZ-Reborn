# Liberty SFZ Reborn 0.10.3 — gestionnaire d'articulations

Le bouton Articulations, au-dessus du clavier, ouvre une page centrale
sans fenêtre flottante. Les sept onglets, le clavier, la bibliothèque et
les commandes de preset restent disponibles. Retour ramène à la page
précédente.

- Sélection des couches A à D ; la bibliothèque cible la couche affichée.
- Catalogue issu des véritables conditions SFZ, noms d'origine et notes MIDI.
- Filtres Toutes, Keyswitches et Conditions ; tri par ordre SFZ, nom ou note.
- Huit lignes par page, navigation par boutons ou molette dans la page.
- Détails de la ligne sélectionnée : conditions, nombre de régions,
  tessiture, choix par défaut et labels multiples.
- État calculé pour la prochaine note : disponible, sélectionnée, prête ou
  condition insatisfaite. Ce n'est pas un indicateur de sample audible.
- Le bouton Choisir modifie uniquement le latch persistant de la couche
  et de la plage concernées. Il ne simule pas de Note On et ne modifie ni
  les notes maintenues, ni les voix, ni le sustain, ni la note précédente.
- Les conditions momentanées et de note précédente demeurent commandées
  par le MIDI ; le gestionnaire ne les force pas. Le véritable MIDI conserve
  le routage multilayer historique.

Le transfert des commandes vers l'audio utilise une file SPSC bornée de
64 éléments. Une génération de banque interdit d'appliquer une ancienne
sélection à une banque remplacée. Le callback publie les états par couche
sous forme d'instantanés atomiques, sans allocation supplémentaire. Si la
file est pleine ou une banque est en chargement, l'interface l'indique.

Les tris et filtres sont des choix d'affichage, pas une réécriture du SFZ.
La sauvegarde d'un mapping modifié et le MIDI Learn restent l'étape suivante.

## Qualification

Le test ArticulationManager vérifie l'isolation couche/plage, les conditions
réelles, le routage MIDI, l'ordre de la file et le rejet des requêtes périmées.
Le test natif ArticulationUI vérifie les clics, le changement de couche,
les filtres et tris, la pagination, le retour et les captures à deux tailles.
