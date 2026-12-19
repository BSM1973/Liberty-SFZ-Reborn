# v0.10.5 — Advanced Articulation Automation

Dans **Articulations**, sélectionnez une ligne SFZ persistante, puis
**Automatisation**. Choisissez un slot de 1 à 16 et cliquez sur **Affecter la
sélection**. Les quatre couches sont indépendantes : même une note SFZ commune
à plusieurs couches ou domaines ne change que le domaine affecté. **Tester le
slot** sélectionne sans générer de note ni modifier le paramètre du DAW.

## Contrôle MIDI et DAW

- Chaque couche dispose de 16 slots et d'un CC optionnel, désactivé par défaut.
  Les flèches permettent de choisir CC20–31 ou CC102–119, en ignorant les CC
  déjà employés par une autre couche. La modulation, les pédales, les RPN/NRPN,
  le changement de banque et les messages de mode restent inchangés.
- Créez une piste CC dans le DAW ou configurez un contrôleur matériel :
  valeur exacte 1–16 = slot, 0 et 17–127 n'activent pas d'articulation.
  Le CC est traité à sa position MIDI dans le bloc, sur tous les canaux hôtes.
- Quatre paramètres automatiques sont ajoutés : **Articulation A/B/C/D**.
  Leurs valeurs discrètes 0–16 sont lues au début du bloc audio. Seul un
  changement déclenche le slot ; 0 est neutre. Repasser par 0 pour réactiver
  le même slot. Un CC ou un keyswitch ultérieur n'est pas écrasé par une valeur
  de paramètre inchangée. À valeur 0, aucune commande hôte n'est émise.
- Le mécanisme est compatible avec la configuration manuelle d'une Expression
  Map qui émet ces CC et valeurs. Aucun fichier propriétaire de DAW n'est
  exporté dans cette version.

## Rappel et sécurité

Le preset et la session contiennent les slots (domaine et note SFZ), le CC et
la valeur du paramètre hôte. Au rappel, seules les affectations encore valides
sont restaurées ; une valeur hôte non nulle sélectionne son slot au premier
bloc. Un ancien preset sans ces données garde le comportement d'origine.
Un changement de banque réinitialise uniquement l'automatisation de la couche
remplacée. La réassignation de notes de la v0.10.4 ne modifie pas les slots,
qui utilisent les notes SFZ d'origine. Les conditions momentané/précédent
restent pilotées par leurs propres événements.

Aucun échantillon ni SFZ n'est édité. La sélection est bornée, sans allocation
dans le callback ni notification hôte provenant du thread audio. Les nouveaux
paramètres sont ajoutés après les paramètres existants avec un nouveau
versionHint AU. Les tests natifs incluent interface, CC, rappel et paramètres ;
la qualification physique Logic/Bitwig/Cubase reste distincte.
