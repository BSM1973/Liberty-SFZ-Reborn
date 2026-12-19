# v0.10.7 — Native DAW Articulation Integration

Depuis **Articulations → Automatisation → Exports DAW**, deux formats s'ajoutent
aux exports Liberty, CSV, REaticulate et MIDI :

- **Logic Pro — Articulation Set (.plist)** : un ArticulationID par slot affecté,
  avec un événement Controller, le numéro du CC de couche (MB1) et la valeur
  exacte du slot (ValueLow). Les ID 1–16 sont conservés même si les slots sont
  clairsemés.
- **Cubase / Nuendo — Expression Map (.expressionmap)** : document XML
  InstrumentMap, une articulation Direction par slot, un seul groupe,
  un événement POutputEvent de type CC (status 176). Le nom contient le slot
  pour différencier les libellés identiques. Les touches distantes ne sont pas
  affectées. Aucun changement de canal, transposition, longueur ou vélocité.

Préparer la couche (affecter au moins un slot et activer un CC) avant l'export.
Le fichier décrit les commandes de cette couche au moment de l'export.
Ne modifie ni SFZ, ni sample, ni mapping Liberty. L'import de mappings moteur
reste au format .libertymap ; les fichiers DAW ne contiennent pas le domaine
SFZ et ne permettent donc pas de reconstruire les routes moteur à eux seuls.
Aucun fichier n'est installé automatiquement dans le DAW.

## Qualification physique à effectuer

### Logic Pro (macOS)
1. Exporter le .plist depuis le plugin; le copier dans le dossier utilisateur
   Articulation Settings (Music/Audio Music Apps), puis charger le jeu
   d'articulations dans l'inspecteur de la piste AU.
2. Enregistrer des notes avec plusieurs ArticulationID (dont des slots
   non contigus). Vérifier que le moteur reçoit exactement le CC et la valeur.
3. Rappeler la session, relire les notes et vérifier que les autres couches
   et les commandes de vélocité/pédale ne changent pas.

### Cubase Pro / Nuendo (macOS et Windows)
1. Importer le .expressionmap dans la fenêtre Configuration des Expression Maps
   et le sélectionner pour la piste instrument VST3.
2. Vérifier les directions, les libellés et les sorties MIDI CC dans la fenêtre
   de configuration. Lire une séquence de directions et des notes.
3. Rouvrir le projet, vérifier l'ordre CC/Note On, les latches et les autres
   couches. Les notes distantes ne sont pas attribuées par le fichier.

Le schéma exporté reprend la représentation XML publique observable des
fichiers Articulation Set et Expression Map ; le format propriétaire complet
n'est pas spécifié publiquement. Qualification physique requise pour
confirmer l'acceptation dans les versions concrètes de Logic et Cubase.
Tests : génération déterministe, échappement XML/UTF-8, slots clairsemés,
refus des CC non autorisés, parsing XML/plist et contrôle des sorties CC.
Les exemples externes servent uniquement de référence de structure ; aucune
banque ou articulation propriétaire n'est copiée dans le projet.

Références de structure et procédures :
- https://github.com/nobodo/logic-pro-x-articulation-sets
- https://github.com/alvsvartr/Cubase-Expression-Maps
- https://github.com/r-koubou/XLS2ExpressionMap
- https://support.apple.com/guide/logicpro/manage-articulations-for-software-instruments-lgcpa041b9bd/mac
- https://www.steinberg.help/r/cubase-pro/15.0/fr/cubase_nuendo/topics/expression_maps/expression_map_setup_r.html
