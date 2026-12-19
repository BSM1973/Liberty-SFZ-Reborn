# v0.11.1 — Professional Articulation Gold Master (candidat)

**Référence intégrée :** v0.11.0, commit 8d2f52336796c62d05c8e52fae1f6b7ab82acc45,
workflow Native instrument 50505097935, deux jobs terminés avec succès.
Le DSP, les banques et les formats d'articulations sont inchangés.

Le verrou de qualification conserve 65 tests CTest sous Windows et 66 sous
macOS (dont LibraryAU). Un test requis absent, dupliqué, interrompu, en échec
ou ignoré empêche la production du manifeste. Les tests supplémentaires
sont autorisés seulement s'ils réussissent aussi. Le workflow teste le
verrou lui-même, exécute la suite existante et vérifie l'installation,
le rappel des banques externes et la protection du catalogue comme auparavant.

Chaque plateforme produit un rapport JUnit et un manifeste JSON liés
au commit, au run et à la tentative. Le manifeste contrôle les binaires
macOS AU/VST3/Standalone (architecture arm64) et Windows VST3/Standalone
(PE x64), ainsi que la présence de l'installateur, et enregistre leurs
empreintes SHA-256. Ces empreintes ne sont pas des signatures cryptographiques.
Le manifeste n'est délivré qu'après les étapes de validation des installateurs
et banques du workflow. Un job rouge ne constitue pas une qualification.

## Verrou humain

Le manifeste indique toujours physical_daw = not_qualified et distribution =
test_only. La réussite CI ne démontre pas la compatibilité dans Logic Pro,
Bitwig, Cubase ou REAPER. Utiliser le kit actualisé 0.11.1 et renseigner le
rapport de tests physiques, y compris les groupes simultanés sur une banque
adaptée, le rappel de session et les exports natifs lorsqu'applicables.
Les tests non effectués restent NON TESTÉ. Aucun résultat n'est présumé.

La diffusion commerciale et la notarisation via Liberty Release Center
nécessitent une décision séparée, après qualification physique.
