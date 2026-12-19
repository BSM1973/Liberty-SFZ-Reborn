# v0.10.8 — Advanced Multi-Articulation Engine

Une combinaison d'articulations est un ensemble de sélections persistantes
indépendantes dans une même couche. Un slot d'automatisation peut désormais
contenir jusqu'à huit cibles distinctes (domaine SFZ et note d'origine).
Les 16 slots de chacune des quatre couches sont conservés (64 au total).
Le domaine legacy est également une cible indépendante.

## Utilisation

Dans Articulations, sélectionner une articulation persistante, puis ouvrir
Automatisation. Choisir le slot, cliquer sur **Ajouter au slot** pour compléter
la combinaison. Revenir au gestionnaire, sélectionner une articulation d'un
autre groupe puis ajouter au même slot. Le compteur affiche le nombre de
groupes. **Voir / retirer groupes** liste les cibles et permet de retirer une
cible ; **Remplacer le slot** remplace toute la combinaison par la sélection
courante, **Effacer le slot** la supprime. Tester le slot avant de l'utiliser
dans le DAW.

Un groupe ne peut contenir qu'une sélection dans un slot : ajouter deux
articulations différentes du même domaine est refusé. Ajouter la même
articulation est sans effet. Exemple : groupe de jeu Legato + groupe de
sourdine Muted + groupe de couleur Dark. Les groupes non mentionnés ne sont
pas modifiés. Les conditions sw_down, sw_up et sw_previous restent commandées
par leurs événements MIDI propres ; aucune note artificielle n'est générée.

## Moteur et compatibilité

Une seule commande GUI, un seul CC ou un changement du paramètre Articulation
A/B/C/D déclenche le slot entier. Le moteur valide toutes les cibles et leurs
domaines avant d'affecter les latches, dans le même callback. Il n'y a pas
d'allocation, d'attaque de voix ou de changement de pédale ; les sélections
s'appliquent aux prochaines notes. Les autres couches sont indépendantes.
Les presets et sessions plus anciens avec des slots simples restent lisibles.

Les maps Liberty simples restent au format v1 ; une map contenant une
combinaison utilise la version 2 avec des lignes `add slot domain note`
après la cible principale. Le format v2 est strict, les groupes dupliqués,
conflits, dépassements de capacité et cibles impossibles sont refusés sans
application partielle. Le rappel d'un slot de session invalide ignore le
slot complet. Les anciennes versions du plugin ne doivent pas ouvrir les
maps v2 : leur décodeur ne comprend pas les combinaisons.

L'export CSV liste une ligne par cible avec la même valeur de slot.
Les exports Logic, Cubase, Reaticulate et MIDI continuent d'émettre un seul
CC par slot : la combinaison est résolue dans Liberty. Le libellé assemble
les noms de ses cibles. Réexporter si la combinaison change. Les exports
propriétaires restent à qualifier dans les véritables DAW.

## Tests

MultiArticulation : combinaison atomique, domaines chevauchants, legacy,
isolation des couches, touches tenues, rejet sans mutation, commande en file,
capacité de huit cibles, rappel validé et map v2. MultiArticulationRecall :
fichiers SFZ réels, preset, session, import v2 et CC. ArticulationUI : création
d'une combinaison depuis le gestionnaire et aperçu en taille compacte.
Les tests précédents restent actifs. Aucun SFZ utilisateur ni sample modifié.
