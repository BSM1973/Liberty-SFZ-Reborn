# v0.10.4 — Keyswitch Editor & MIDI Learn

Dans le gestionnaire d’articulations, sélectionnez une ligne persistante puis
**Éditer**. Saisissez une note MIDI (0 à 127), ou activez MIDI Learn et jouez une
note sur un clavier MIDI externe. La note capturée n'est pas jouée ; validez
avec **Appliquer**. Le clavier visuel affiche la nouvelle position et l'ancienne
commande est désactivée. Le champ de nom est propre à la couche ; le mapping
MIDI est global au rack, car les notes SFZ sont distribuées aux couches et
domaines comme auparavant. Les conditions momentanées et de note précédente
ne sont pas réassignables.

Un mapping est refusé pour une zone jouable, une commande réservée (y compris les
trous de plage SFZ), une condition, une destination déjà attribuée ou si des
notes sont tenues. Aucune modification du fichier SFZ ou des samples. Le rappel
de session et de preset restaure les mappings valides ; les anciens presets
sans ces données utilisent les notes originales. Le remplacement d'une banque
réinitialise le mapping global ; les noms sont conservés pour les couches
inchangées. Le bouton de réinitialisation remet les champs aux valeurs SFZ,
puis Appliquer valide. Le nom personnalisé est partagé par les articulations
de même note SFZ dans une couche.

Tests : KeyswitchEditor (moteur, conflits, ownership), ArticulationUI (édition,
apprentissage, clavier), KeyswitchRecall (preset et session) et suite existante.
