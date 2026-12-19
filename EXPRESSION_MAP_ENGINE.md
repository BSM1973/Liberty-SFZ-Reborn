# v0.10.6 — Professional Expression Map Engine

Dans **Articulations → Automatisation**, quatre nouvelles commandes sont
disponibles par couche :

- **Auto-affecter** : affecte les commandes persistantes distinctes en ordre
  SFZ aux slots libres, sans écraser les slots déjà affectés. Les commandes
  excédant les 16 slots sont comptées et signalées. Les conditions momentanées
  et de note précédente ne sont pas transformées en slots.
- **Importer map** : charge un fichier Liberty `.libertymap`.
- **Exporter map** : sauvegarde les slots et le CC de la couche.
- **Exports DAW** : table CSV, banque REAPER/Reaticulate ou clip MIDI standard.

## Format portable Liberty (version 1)

UTF-8, format textuel déterministe : empreinte de la structure articulatoire du
SFZ, numéro de CC (-1 = désactivé), slots (1–16), domaine SFZ (-1 = legacy), note
SFZ (0–127), libellé indicatif. Aucune référence absolue, donnée audio ou
ressource propriétaire. L'empreinte n'est pas une signature de sécurité ; elle
vérifie la structure de contrôle, pas l'identité audio. Import possible dans
une autre couche avec la même structure articulatoire.

L'import remplace les slots et le CC de la seule couche choisie, remet son
paramètre DAW à 0 et ne modifie ni les noms personnalisés déjà présents ni les
notes remappées de la v0.10.4. Les libellés exportés sont informatifs.
Un fichier invalide, une banque incompatible, un CC déjà affecté à une autre
couche ou une banque remplacée pendant le dialogue provoque un refus sans
application partielle. Les fichiers sont limités à 64 Kio ; l'écriture se fait
par remplacement atomique.

## REAPER — Reaticulate

Configurez le CC de la couche et affectez les slots voulus avant l'export.
Le fichier `.reabank` contient des programmes 1–16 qui envoient le CC choisi
avec la valeur du slot. Ajoutez la banque à Reaticulate (voir
https://reaticulate.com/reabank/), qui génère son identifiant de banque.
Associations et labels se réfèrent au mapping au moment de l'export ;
réexportez après modification et mettez à jour la banque dans le DAW.
Les commandes ne sont pas des notes, elles ne déclenchent aucun échantillon.

## Logic, Cubase, Bitwig et autres DAW

Le fichier `.mid` est un clip de référence SMF 0 à 480 PPQN (120 BPM),
avec marqueurs et événements CC sur le canal 1, espacés d'un temps.
Il ne contient aucune note jouable. Importez dans une piste MIDI connectée
au plugin ; utilisez les valeurs du CSV pour créer manuellement vos
articulations ou pour automatiser le paramètre Articulation A/B/C/D.
Les formats propriétaires Cubase .expressionmap et Logic .plist ne sont
pas produits dans cette version et leur import/export natif reste à qualifier.
Ni Logic, ni Cubase, ni REAPER n'ont fait l'objet d'une qualification physique
dans cette étape. La syntaxe Reaticulate est celle documentée publiquement.
L'import natif concerne exclusivement le format Liberty.

## Tests

ExpressionMap : encodage, décodage, accents, CRLF/BOM, fichiers tronqués,
doublons, limites, CC protégés, conflits, empreinte, auto-affectation et
exports. ArticulationUI vérifie l'auto-affectation. KeyswitchRecall vérifie
les quatre fichiers sur disque, le rappel de la map et la lecture du SMF par
JUCE, en plus de la suite existante.

Depuis la v0.10.7, les exports XML Logic et Cubase ont été ajoutés ; voir DAW_ARTICULATION_INTEGRATION.md.
