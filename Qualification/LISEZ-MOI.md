# LIBERTY SFZ REBORN v0.11.0 — Qualification DAW

Ce kit ne contient ni installateur, ni banque externe. Il utilise la banque
d'usine **Articulations**, incluse dans l'instrument. Il ne valide pas les DAW
à lui seul. La version installée doit être 0.11.0.

## Préparation (une fois par DAW)

1. Créer un projet vide, tempo 120 BPM, mesure 4/4. Insérer Liberty SFZ Reborn
   sur une piste instrument, canal MIDI 1. Utiliser AU dans Logic Pro et
   VST3 dans Bitwig, Cubase ou REAPER. Utiliser la banque **Articulations**
   dans la couche A seule, sans effets ni arpégiateur/séquenceur.
2. Dans Articulations > Automatisation, affecter Soft (note MIDI 36) au
   slot 1 et Bright (note MIDI 38) au slot 16. Activer CC 22 sur la couche A.
   Aucun autre layer ne doit utiliser CC 22. Le nom d'octave peut différer
   selon le DAW ; les numéros MIDI sont la référence.
3. Enregistrer un preset de qualification. Ne pas modifier les banques.

## Test commun (environ 10 minutes)

- Importer **01-Keyswitch.mid** au début du projet. Lire les huit mesures.
  Attendu : Soft, Bright, Soft, Bright, une couleur toutes les deux mesures,
  trois notes musicales par couleur. Les touches de sélection ne sonnent pas.
- Remplacer le clip par **02-CC22.mid**, sans changer le preset.
  Attendu : mêmes notes et mêmes timbres, via CC 22 valeurs 1 et 16.
  Vérifier la sélection affichée. Les événements CC sont placés avant les notes.
  Pour comparer objectivement, exporter les deux passages au même niveau,
  sans normalisation ni traitement de piste, et les écouter en alternance.
- Lire seul **03-Controle-Silence.mid** après arrêt complet / nouvelle
  instance, sans note précédente. Attendu : silence intégral, avec changement
  des articulations. Aucune note parasite.
- Supprimer les clips de contrôle ; créer un clip de notes musicales et
  automatiser **Articulation A** : valeurs 1 et 16 (ou 1/16 et 100 % en
  représentation normalisée), avant les notes. Ne pas envoyer de CC en parallèle.
  Attendu : mêmes timbres. Une valeur stable ne doit pas écraser un changement
  MIDI ultérieur.
- Sauvegarder le projet, fermer le DAW, le relancer et rouvrir le projet.
  Vérifier les slots, le CC, la banque et la lecture. Tester aussi le preset.
- Refaire à 48 kHz/64 échantillons, puis 48 kHz/256. Noter le buffer réellement
  utilisé. Si 64 n'est pas disponible, ne pas inventer ce résultat.
  Vérifier absence de crash, notes bloquées ou coupure anormale. Ne pas
  confondre ce test avec une mesure de latence ou un test d'endurance.

## Exports natifs (à vérifier dans le vrai hôte)

Exporter le jeu d'articulations depuis Liberty après la configuration des slots.
Dans Logic, importer le .plist en jeu d'articulations et affecter les ID 1/16
aux notes. Dans Cubase, importer le .expressionmap et sélectionner les
directions 1/16. Dans REAPER avec Reaticulate, importer le .reabank.
Comparer le son et les sélections au clip de référence puis rouvrir le projet.
Pour Bitwig, utiliser CC 22 ou le paramètre Articulation A. Ne pas prétendre
que Bitwig importe les formats propriétaires Logic ou Cubase.

## Combinaisons

La banque d'usine Articulations est mono-groupe. Pour qualifier physiquement
les combinaisons de groupes, utiliser une banque autorisée comportant au
moins deux domaines SFZ indépendants. Affecter deux cibles au même slot,
déclencher par un seul CC, vérifier les deux sélections et l'absence de
changement dans l'autre couche, sauvegarder et rouvrir le projet.
Si aucune banque appropriée n'est disponible, indiquer NON TESTÉ.

## Résultat

Ouvrir RESULTATS.csv (ou répondre directement dans la conversation) :
OK / ÉCHEC / NON TESTÉ pour chaque colonne, version du DAW et configuration.
Si ÉCHEC, préciser le test, le format, la fréquence et le buffer, joindre une
capture d'écran et si possible le projet de test ou les deux exports audio.
Ne pas transmettre de projets personnels. Les tests CI automatisés ne sont
pas des tests physiques et les champs restent vides à la livraison.
