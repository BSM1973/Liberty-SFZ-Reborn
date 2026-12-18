# Liberty SFZ Reborn

Instrument virtuel de Liberty Music Software · version 0.9.5 · JUCE et C++17.

## Édition client

L’instrument joue les sons embarqués et les librairies Liberty installées sur l’ordinateur. L’acheteur peut chercher un son, le marquer en favori, superposer quatre couches, programmer ses effets et enregistrer ses propres presets `.reborn`. Les presets et les projets rappellent les banques par leur identifiant dans le catalogue. Le bouton **Ouvrir un preset…** et le glisser-déposer acceptent les presets. Le lecteur refuse les SFZ externes, y compris les chemins enregistrés dans une ancienne session.

Le catalogue du build public comprend les cinq sons de démonstration et quatre banques SFZ intégrées, **GlassKeys**, **Alternance**, **Articulations** et **Boucles**. Pour un essai, sélectionner **Articulations** et jouer le do central (note MIDI 60). Le preset **Glass Split.reborn**, dans l’archive **Liberty-SFZ-Reborn-Catalogue**, combine deux banques incluses. Jouer les notes MIDI 59 et 60, puis répéter la 60 pour entendre l’alternance.

Les installateurs de test se trouvent dans le dernier build vert de **Native instrument**. Le PKG est destiné aux Mac Apple Silicon sous macOS 15 ou ultérieur et installe AU, VST3 et Standalone. L’EXE Windows x64 installe VST3 et Standalone. Ces installateurs de bêta sont non signés et le PKG devra être notarisé avant la distribution commerciale.

## Installer une librairie achetée

**Mettre le lecteur à jour.** Quitter la station audio et le lecteur autonome, puis installer **Liberty SFZ Reborn 0.9.5**. Le lecteur retrouve les banques déjà installées avec l’identité éditeur de Liberty Music Software. Leurs installateurs et les projets existants restent utilisables.

Pour une nouvelle banque, exécuter son installateur Mac ou Windows. Dans **Bibliothèque**, cliquer sur **Actualiser les librairies**. Si plusieurs librairies sont disponibles, ouvrir **Toutes les catégories** et choisir le nom donné à la librairie dans Liberty Library Studio. Ses instruments SFZ apparaissent alors dans la liste et se jouent hors ligne.

Pour essayer, télécharger l’installateur indépendant **Glass Studio 1.0.0**, actualiser les librairies dans le lecteur et choisir **Glass Studio**. Cette démonstration utilise deux SFZ d’exemple également présents dans le catalogue embarqué. En sélectionnant le filtre Glass Studio, on joue les copies fournies par l’installateur de la librairie. Après désinstallation, le plug-in et les autres librairies restent disponibles. La banque à réinstaller est indiquée si elle manque au rappel du projet.

## Organiser les librairies installées

Dans la colonne **Bibliothèque**, sélectionne la librairie dans le menu des catégories. **Déplacer…** permet de la monter ou de la descendre dans la liste. Si toutes les catégories sont affichées, le lecteur te propose d’abord de choisir la librairie. L’ordre est mémorisé sur cet ordinateur et les fichiers audio restent à leur emplacement.

**Supprimer…** affiche le nom et le dossier de la librairie. **Mettre à la corbeille** retire les sons installés. **Annuler** ferme la fenêtre. Un projet enregistré qui utilisait la librairie pourra retrouver ses sons après réinstallation avec le même installateur.

## Stockage sur un disque externe

Dans **Bibliothèque**, clique sur **Disque…**, puis sur **Choisir un dossier externe…**. Sélectionne un dossier dédié sur ton disque SSD ou disque dur. Le lecteur mémorise cet emplacement pour le Standalone, AU et VST3 sur cet ordinateur.

Les installateurs continuent d’installer les banques dans le dossier interne standard. Pour libérer de l’espace, quitte la station audio et le Standalone, ouvre le dossier interne avec **Disque… > Ouvrir le dossier interne**, puis copie chaque dossier complet de banque (manifest.json, manifest.sig et Content) dans le dossier externe. Ne renomme pas les identifiants. Si une copie existe aux deux emplacements, le lecteur utilise d’abord la copie interne. Après la copie, place uniquement l’ancien dossier interne dans la corbeille (sans la vider), relance puis clique sur **Actualiser** et vérifie que les sons jouent depuis le disque externe avant de vider la corbeille.

Si le disque est absent, les banques internes restent disponibles. Reconnecte le disque, clique sur **Actualiser** et rouvre les projets qui avaient été chargés pendant son absence. Si le disque change de lettre Windows ou de nom de volume macOS, sélectionne à nouveau son dossier. **Désactiver le dossier externe** retire seulement l’emplacement des préférences, sans supprimer les fichiers. Les banques restent authentifiées par leur manifeste signé : cette option ne permet pas d’importer des SFZ tiers.

## Vendre ses propres librairies

Sur Mac Apple Silicon (macOS 15 ou ultérieur), **Liberty Library Studio** prépare une librairie à partir de tes SFZ et crée ses installateurs commerciaux Mac et Windows sans transfert vers un PC après configuration. Décompresser le ZIP de l’application, la glisser dans **Applications**, puis l’ouvrir d’un double-clic. Le build **Native instrument** fournit aussi l’application dans l’artefact **Liberty-SFZ-Reborn-Publisher-macOS** et le kit complémentaire dans **Liberty-SFZ-Reborn-Publisher-Windows**.

1. Dans **Identité éditeur**, la mention **Éditeur reconnu sur ce Mac** confirme que l’application a retrouvé la clé créée avec l’ancien kit. Réutiliser son mot de passe. Lors d’une première installation sans clé existante, choisir **Créer ma clé…**. Conserver une sauvegarde privée de la clé et du mot de passe.
2. Déposer le dossier des SFZ et de leurs échantillons, choisir les instruments, le nom et la version.
3. Choisir **Créer l’installateur macOS**, **Créer l’installateur Windows** ou **Créer le pack commercial complet**. Choisir le dossier de livraison et saisir le mot de passe de la clé éditeur officielle. Au premier lancement commercial, autoriser GitHub CLI dans le navigateur avec le compte BSM1973.
4. Studio transfère la banque authentifiée sous chiffrement age dans un brouillon technique temporaire. Liberty Release Center utilise ses identifiants Apple existants et Inno Setup côté Windows. Le PKG n’est livré qu’après acceptation Apple et validation du ticket et de Gatekeeper. Les résultats sont retournés chiffrés. Le pack complet contient les deux installateurs (avec les éventuels volumes .bin Windows) et une notice client dans un ZIP. L’EXE Windows n’est pas signé Authenticode. Aucun certificat Apple, Wine ni Inno Setup n’est nécessaire sur le Mac.
5. Pour un essai local sans connexion Internet, choisir **Créer un PKG de test (non notarisé)** dans le menu des autres options. Ne pas le présenter comme notarisé.

**Identité du lecteur.** Depuis la version 0.9.1, le lecteur intègre la clé publique de Liberty Music Software. Les banques déjà signées avec cette identité sont compatibles sur Mac et Windows. Sur le Mac éditeur, conserver la paire de clés utilisée pour ces banques et réutiliser son mot de passe lors des prochaines créations. La compilation utilise `packaging/PublisherPublicKey.pem` par défaut. Un autre éditeur peut construire son propre lecteur en fournissant sa clé publique avec `-DREBORN_PUBLISHER_PUBLIC_KEY=/chemin/PublisherPublicKey.pem`.

Les acheteurs reçoivent le lecteur compatible et les installateurs de leurs librairies. Pour publier une mise à jour, conserver l’identifiant de la librairie et les chemins relatifs des instruments déjà vendus, puis augmenter la version. Le lecteur vérifie l’origine du catalogue et l’intégrité des fichiers utilisés. Le système fonctionne hors ligne. La signature de contenu est distincte de la signature et de la notarisation des installateurs.

## Modifier les sons embarqués du lecteur

Sur ta machine de production, placer les SFZ, leurs fichiers inclus et leurs échantillons dans un dossier privé. Conserver les sous-dossiers et les références relatives. Cette commande prépare par exemple un piano et une basse sous macOS ou dans un shell Bash.

~~~sh
cmake -S . -B build-client -DCMAKE_BUILD_TYPE=Release -DREBORN_FACTORY_ONLY=ON \
  -DREBORN_FACTORY_DIR="/Volumes/Studio/Catalogue Liberty" \
  "-DREBORN_FACTORY_ENTRIES=Pianos/Piano feutré.sfz;Basses/Sub.sfz"
cmake --build build-client --config Release --target Reborn_All
~~~

`REBORN_FACTORY_ENTRIES` est la liste des SFZ autorisés, chacun désigné par son chemin relatif au dossier privé. Le constructeur intègre leurs mappings et les échantillons référencés aux binaires. Une mise à jour conserve les presets existants si les banques gardent leurs identifiants. Pour modifier le contenu inclus dans le lecteur lui-même, ajouter son entrée et reconstruire le plug-in. Les librairies installées séparément suivent le processus de vente ci-dessus. Conserver les banques commerciales hors du dépôt GitHub public. Ce mécanisme limite le chargement de sons par le lecteur. Les échantillons distribués ne sont pas chiffrés. L’archive compressée embarquée doit peser moins de 2 Gio.

## Édition auteur et anciennes sessions

Une compilation séparée avec `-DREBORN_FACTORY_ONLY=OFF` donne accès à l’import libre des SFZ pour les écouter et les préparer. Les sessions et presets de la bêta 0.7.21 qui pointent vers des SFZ personnels nécessitent cette édition ou la bêta d’origine. Les deux configurations utilisent les mêmes identifiants de plug-in et noms de fichiers. Pour travailler avec les deux, conserver l’édition auteur Standalone dans un dossier séparé. Les sections historiques ci-dessous décrivent notamment les fonctions d’import et de relocalisation de l’édition auteur.

## Rouvrir un projet dont les banques et les prises ont été séparées — version 0.7.20

Quand le SFZ et ses échantillons ont changé d’emplacement, les deux choix se font à la suite dans le bandeau. Retrouver d’abord le SFZ avec **Choisir un SFZ…** ou **Dossier…**. Si la banque retrouvée réclame un fichier audio, le bandeau indique son nom et celui de l’échantillon. Cliquer sur **Dossier audio…** ou y déposer le dossier qui contient directement le fichier affiché. **Autre SFZ…** permet de revenir sur un choix de banque.

Le son en cours reste jouable pendant la recherche. Après la récupération de toutes les couches, enregistrer le projet ou le preset pour retrouver les chemins au prochain chargement.

Pour l’essayer sur une copie de **Glass Split**, renommer `Banks` en `Banques concert`, puis déplacer `Soft.wav` et `Bright.wav` dans un dossier `Prises audio`. Laisser `Mapping` auprès des SFZ. Ouvrir `Presets/Glass Split.reborn`, indiquer `Banques concert`, puis `Prises audio` lorsque chaque banque le demande. Jouer les notes MIDI 59 et 60 pour vérifier le split et répéter la note 60 pour entendre l’alternance des prises.

## Retrouver les échantillons audio d’un SFZ — version 0.7.19

Si le SFZ est à sa place mais qu’un fichier son a déménagé, le bandeau **Audio manquant** affiche la couche et le nom du fichier. Cliquer sur **Dossier audio…** ou déposer sur le bandeau le dossier qui contient directement ce fichier. Par exemple, pour `Piano/Samples/C4.wav`, choisir le dossier qui contient maintenant `C4.wav`. Les fichiers audio doivent conserver leurs noms.

Ce choix s’applique aux autres échantillons que la même banque cherchait dans le même répertoire. Si un autre fichier a été rangé ailleurs, le bandeau demande son dossier à son tour. Deux couches qui utilisent des banques différentes peuvent ainsi retrouver chacune leur propre fichier, même si les noms sont identiques. Un échantillon revenu à l’emplacement prévu par le SFZ reprend la priorité.

Après la récupération, enregistrer la session ou le preset `.reborn` pour mémoriser les dossiers audio. Les nouveaux chemins sont conservés dans le projet ou le preset. Le SFZ d’origine peut donc rester en lecture seule.

## Retrouver plusieurs banques dans un dossier — version 0.7.18

Si les banques d’un projet ont changé de disque, rouvrir la session ou le preset `.reborn`, puis cliquer sur **Dossier…** dans le bandeau **SFZ introuvable**. On peut aussi déposer le dossier directement sur le bandeau. L’instrument cherche les SFZ manquants dans ce dossier et ses sous-dossiers. Les banques déjà accessibles gardent leur emplacement.

La recherche utilise le nom de fichier enregistré. Si un nom est absent, apparaît plusieurs fois ou désignait deux banques distinctes, le bandeau indique la couche à vérifier. Utiliser **Choisir un SFZ…** pour désigner le bon fichier, notamment s’il a été renommé. Le son précédent reste jouable jusqu’à la récupération de toutes les couches. Enregistrer ensuite le projet ou le preset pour conserver les chemins retrouvés.

Pour essayer avec le kit **Glass Split**, renommer son dossier `Banks` en `Banques concert`, ouvrir `Presets/Glass Split.reborn` et déposer `Banques concert` sur le bandeau. Jouer les notes MIDI 59 puis 60 pour entendre la transition entre GlassKeys et Alternance.

## Retrouver une banque déplacée — version 0.7.17

Quand une session de la station audio ou un preset `.reborn` réclame un SFZ introuvable, le bandeau en haut de l’instrument indique la couche et le fichier recherchés. Cliquer sur **Choisir un SFZ…** pour sélectionner le fichier à son nouvel emplacement, ou le déposer directement sur le bandeau. Le fichier peut avoir été renommé. Les fichiers de mapping inclus doivent rester accessibles. Si les échantillons ont changé de dossier, le bandeau permet de poursuivre avec **Dossier audio…**.

Si plusieurs couches partageaient exactement la même référence, un seul choix suffit. Pour des références différentes, l’instrument demande les fichiers manquants l’un après l’autre. Le son précédent reste jouable pendant la recherche. Les couches et les réglages de la session ou du preset sont rappelés ensemble lorsque toutes les banques nécessaires sont disponibles.

**Enregistrer après la récupération** pour conserver les nouveaux chemins. Pendant la recherche, la station audio reçoit encore l’état du son actuellement chargé. Pour mettre à jour le fichier `.reborn` lui-même, utiliser **Enregistrer** dans la vue **Couches** après le rappel.

## Déplacer un preset avec ses banques SFZ — version 0.7.16

Pour transporter un son, réunir les fichiers SFZ, leurs échantillons et leurs éventuels fichiers de mapping sous un dossier commun. Dans **Couches 06**, enregistrer le preset `.reborn` dans ce dossier ou dans un sous-dossier `Presets`. Copier ensuite le dossier complet sur le disque de destination en gardant la même organisation.

À l’ouverture du preset, l’instrument utilise en priorité les SFZ de la copie, même si les originaux sont encore accessibles. Il conserve aussi le chemin d’origine pour retrouver une banque partagée qui n’a pas été copiée. Un preset antérieur à la 0.7.16 peut être ouvert à son ancien emplacement puis enregistré à nouveau pour bénéficier de ces références relatives. Les sessions de la station audio continuent d’utiliser leurs chemins enregistrés.

Le kit **Liberty-SFZ-Reborn-Portable-Example** du build comprend un preset et ses échantillons. Extraire l’archive, déposer **Presets/Glass Split.reborn** sur le plugin, puis jouer de part et d’autre du do central (note MIDI 60). La couche A joue GlassKeys sous cette note. La couche B alterne deux prises à partir du do central. Le bouton **Ouvrir** de la page **Couches** permet aussi de charger ce preset.

## Retrouver un instrument et conserver sa bibliothèque — version 0.7.15

Dans **Bibliothèque**, saisir `atlas granulaire` pour retrouver Glass Atlas. La recherche combine tous les mots saisis, dans l’ordre de son choix. Elle reconnaît les noms d’instruments, les catégories françaises et anglaises, ainsi que les noms et dossiers des fichiers SFZ importés. Par exemple, `piano feutre` retrouve Aurora Felt. Coller le chemin complet d’un SFZ permet de choisir la bonne référence si deux noms ne diffèrent que par un accent. Les filtres de catégorie et de favoris continuent de s’appliquer aux résultats.

La station audio est avertie lorsqu’on ajoute ou retire une étoile, change de langue, ajoute une référence SFZ ou affecte une banque à une couche. L’ouverture d’un preset `.reborn` lui est également signalée si le son change. Pour rappeler ces réglages à la prochaine ouverture, enregistrer le projet. La bibliothèque et les favoris appartiennent à chaque projet.

## Voir et écouter les boucles SFZ — version 0.7.14

Dans **Lecture** et **Échantillon**, la forme d’onde indique la portion qui se répétera à la prochaine préécoute, également en vue agrandie. En mode **MIDI**, une boucle de maintien définie dans le SFZ se répète pendant la tenue de la note et laisse jouer la suite de l’échantillon au relâchement. Une boucle continue se répète aussi pendant le relâchement de l’enveloppe. En mode **Source**, activer le bouton de boucle répète toute la découpe.

Quand la découpe ne recouvre qu’une partie de la boucle SFZ, seule la partie commune se répète. Pendant la répétition, l’interpolation relie la fin de la boucle à son début, y compris si l’échantillon et la session utilisent des fréquences différentes.

Pour entendre la différence, charger [Boucles.sfz](Examples/Boucles.sfz) avec les fichiers Soft.wav et Bright.wav du dossier Examples. Jouer un do doucement puis fort. Sur la première prise, la boucle de maintien s’étend de 0,25 à 0,75 s. Sur la seconde, la boucle continue s’étend de 0,50 à 1,00 s. Sélectionner la première région, rester en mode MIDI classique et régler **Fin** à 10 %. La prochaine note joue cet extrait une fois. Activer ensuite le bouton de boucle pour répéter l’extrait entier.

## Écouter une prise précise — version 0.7.13

Charger **Examples/Alternance.sfz**, sélectionner **Bright.wav** avec la flèche droite, choisir **Source**, puis lancer **Préécoute**. L’instrument lit immédiatement cette deuxième prise. Revenir sur **MIDI** et relancer la préécoute joue **Soft.wav**, puis **Bright.wav** à la frappe suivante. L’écoute de la source laisse intacte la position de l’alternance.

Les boutons **MIDI** et **Source** se trouvent sous la forme d’onde dans **Lecture** et **Échantillon**, y compris en vue agrandie. MIDI est le mode initial et emprunte le même trajet que le clavier. Source lit un seul échantillon de la région affichée à sa hauteur enregistrée et conserve sa stéréo. Il permet aussi d’écouter directement un échantillon de relâchement ou une région soumise à une articulation.

En mode Source, les bornes `offset` et `end` du SFZ et les poignées de découpe délimitent l’extrait à la prochaine préécoute. Les boutons de lecture inversée et de boucle agissent pendant l’écoute. La boucle répète cet extrait. Le réglage de gain, la sourdine et le limiteur master s’appliquent à la sortie. Le signal direct contourne les effets d’instrument et le mixage des couches. Arrêter la préécoute laisse les notes MIDI tenues continuer.

## Parcourir les régions SFZ — version 0.7.12

Dans **Lecture** et **Échantillon**, les flèches en haut de la forme d’onde parcourent les régions de la couche A. Pour un accès direct, cliquer sur le nom de l’échantillon, saisir une partie du nom ou le numéro de région, puis valider avec Entrée. Échap ferme la liste. Ces commandes restent accessibles en vue agrandie.

Pour essayer sans clavier MIDI, charger **Examples/GlassKeys.sfz**, cliquer sur **Préécoute** pour écouter **Soft.wav**, puis sélectionner **Bright.wav** avec la flèche droite et relancer **Préécoute**. L’affichage indique le nom de l’échantillon, sa tessiture et sa plage de vélocité. La préécoute emprunte le trajet MIDI habituel de l’instrument. Si un round robin ou une autre condition de la banque déclenche une région différente, la ligne de transport indique le numéro de la région jouée pendant la préécoute manuelle.

**Suivre MIDI** est actif à l’ouverture. Choisir une région manuellement fixe la forme d’onde et l’enveloppe sur cette région pendant que le clavier continue à jouer. Réactiver **Suivre MIDI** ramène l’affichage sur la dernière région déclenchée. Le curseur et les grains s’affichent lorsque le moteur suit une voix active de la région à l’écran. Remplacer la banque de la couche A réactive le suivi.

## Préécoute des régions SFZ — version 0.7.11

Dans **Lecture** ou **Échantillon**, le bouton **Préécoute** envoie une note choisie à partir de la région affichée. Il privilégie la note racine du SFZ, respecte la plage de clavier de la couche A et évite les touches d’articulation des quatre couches. Il choisit une vélocité qui, après la courbe de jeu, atteint la plage de la région. La note et la vélocité d’entrée figurent sous le numéro de région. Si la plage est inaccessible, le bouton indique pourquoi la préécoute est indisponible.

Pour entendre la différence, charger **Examples/GlassKeys.sfz** en mode MIDI Direct avec la courbe Naturelle. Dès l’ouverture, lancer la préécoute pour écouter la couche douce. Arrêter, jouer puis relâcher un do central à forte vélocité, puis relancer la préécoute pour écouter la couche brillante. Les articulations, les alternances de prises, les accords, l’arpégiateur et les autres traitements MIDI continuent de s’appliquer.

Agrandir la forme d’onde conserve les boutons **Préécoute / Arrêter**, boucle et lecture inversée sous le graphe. Dans **Échantillon**, Granulaire et Gel restent également accessibles. Arrêter la préécoute relâche sa note. Une note tenue au clavier conserve sa propre durée, et une région SFZ de relâchement suit le comportement prévu par la banque.

## Voyants MIDI et AUDIO — version 0.7.10

En haut à droite, **MIDI** clignote quand l’instrument traite une note ou un contrôleur pris en charge. Le clavier de la façade et la préécoute déclenchent aussi ce voyant. **AUDIO** s’allume dès qu’un des deux canaux atteint −60 dBFS en sortie, après le limiteur et la sourdine. Sur un son tenu, le voyant MIDI peut donc s’éteindre pendant que le voyant AUDIO reste allumé. À l’inverse, bouger la molette de modulation sur un clavier MIDI sans jouer de note peut allumer MIDI seul.

Cliquer sur **MIDI / AUDIO** pour consulter l’état du moteur, la fréquence d’échantillonnage et la taille du dernier bloc traité. Cliquer à nouveau sur le bouton ou appuyer sur Échap pour fermer le panneau.

## Sortie master — version 0.7.9

Dans le coin supérieur droit, les deux barres montrent les crêtes gauche et droite du signal envoyé au logiciel hôte ou à la sortie de l’application autonome. Elles mesurent le son après le limiteur et la sourdine. La valeur en dB près du potentiomètre indique le réglage de gain.

Glisser sur le potentiomètre ou sur la valeur pour régler le gain de −60 à +12 dB. La molette règle le niveau par pas de 1 dB, ou de 0,1 dB avec Maj. Un double-clic ramène le gain à 0 dB. Le paramètre **Master** reste automatisable dans le logiciel hôte.

Cliquer sur le haut-parleur pour couper ou rétablir le son. Une transition de 5 ms accompagne les changements de gain et de sourdine. Les notes tenues, le délai et la réverbération continuent de jouer pendant la sourdine.

## Comparaison des macros A/B — version 0.7.8

Régler un son avec **A**, puis cliquer sur **B** au bas du panneau des macros. À la première visite, B reprend les quatre valeurs de A. Modifier B, par exemple en augmentant **Caractère** et **Espace**, puis alterner entre A et B pour comparer les deux réglages sur le même instrument. Les touches A et B restent accessibles sur chaque onglet.

**Caractère** déplace la coupure du filtre, **Mouvement** dose le vibrato du LFO, **Espace** ajuste le mélange de la réverbération quand son insert est actif et **Texture** dose la saturation avant le rack. Le volume master, les banques SFZ et les réglages des inserts sont communs aux deux écoutes. Un double-clic rétablit la valeur d’usine d’une macro. La flèche circulaire rétablit les quatre macros de la banque affichée.

Les quatre paramètres d’automation existants pilotent la banque active. Une session ou un preset `.reborn` mémorise les deux réglages et la sélection A/B. Un ancien preset s’ouvre sur A avec ses valeurs d’origine.

## Clavier MIDI de la façade — version 0.7.7

Une touche cyan indique une note enfoncée. Sous la pédale de sustain, elle devient violette quand on relâche la touche et s’éteint au lever de la pédale. Le clavier montre les notes reçues avant la génération des accords, des pas d’arpège et des séparations de couches. Le sélecteur d’octave permet de jouer de MIDI 0 à 127. À l’extrémité haute, les touches qui dépassent 127 sont grisées.

Les seize canaux MIDI, le clavier à la souris et la préécoute peuvent tenir une même note. La première pression déclenche le son et le dernier relâchement libère la note. Une nouvelle attaque sur le même canal conserve le redéclenchement. La pédale CC64 est commune aux quatre couches. Si deux contrôleurs la maintiennent, le dernier à la relever libère les notes soutenues.

CC123 relâche les touches du canal qui l’envoie et respecte la pédale. CC120 et le bouton de panique coupent le son de tout l’instrument.

## Bibliothèque SFZ et rappel de session — version 0.7.6

Déposer plusieurs fichiers SFZ pour les ajouter à la bibliothèque. Le premier se charge sur A ou sur la couche sélectionnée dans **Couches 06**. Si deux banques portent le même nom, leur dossier apparaît sous le titre. Saisir une partie du nom ou du chemin pour les retrouver. La recherche, la catégorie et le filtre des favoris peuvent être combinés. Les flèches parcourent les résultats de cette liste et l’étoile de la carte agit sur la couche affichée.

À la réouverture d’une session, l’instrument retrouve l’ordre de sa bibliothèque, ses favoris, sa langue et ses quatre couches. Une référence inactive peut rester dans la liste même si son disque est débranché. Si une banque nécessaire est introuvable, utiliser le bandeau pour la retrouver. Si le fichier SFZ est présent et qu’un échantillon manque, indiquer son nouvel emplacement avec **Dossier audio…**.

Un preset `.reborn` rappelle les banques et les réglages de jeu en conservant la bibliothèque, les favoris et la langue de la session en cours. Les banques du preset s’ajoutent à la liste si nécessaire.

## Enveloppe et filtre dans Lecture 01 — version 0.7.5

La courbe cyan montre l’enveloppe d’une nouvelle note pour la région affichée de la couche A. Jouer deux touches associées à des régions SFZ différentes permet de comparer leurs attaques et leurs relâchements. Les quatre potentiomètres mettent à l’échelle les valeurs `ampeg_*` définies par la banque. Le tracé prévoit une tenue de 500 ms après le déclin pour rendre le palier de sustain visible. Le numéro de région et la durée totale de cet exemple figurent au-dessus du graphe. Au clavier, lever la touche pendant l’attaque déclenche le relâchement à partir du niveau déjà atteint.

La courbe violette montre le gain du filtre en dB suivant la fréquence, avant la saturation et les effets. Choisir LP24 ou LP12 pour comparer les pentes des deux passe-bas, HP12 pour le passe-haut ou BP12 pour le passe-bande. Le tracé suit la coupure, la résonance, la macro Caractère et la fréquence d’échantillonnage de l’hôte. Il représente la réponse de base avec la molette au repos et les modulations de coupure à zéro.

## Modulation 03 — version 0.7.4

Pour entendre le lissage, ouvrir **Modulation 03** avec Aurora Felt. Choisir la forme carrée du LFO et maintenir un accord. Le routage d’usine relie déjà le LFO à la coupure du filtre. Partir de 0 ms puis augmenter le lissage. Les transitions du filtre s’adoucissent. La courbe montre 1,2 seconde de modulation en régime établi, avec la fréquence, la profondeur, la phase et le lissage choisis.

La matrice accepte quatre routages bipolaires. Un nouveau routage démarre à 0 %. Pour essayer la molette de modulation, choisir la molette comme source et le panoramique comme destination. À +100 %, lever la molette déplace le son vers la droite. À −100 %, le mouvement s’inverse. Un double-clic au niveau du curseur remet la quantité à zéro. Le bouton marche/arrêt permet de comparer à l’oreille tout en conservant le réglage.

Le filtre et la texture sont communs aux voix d’une couche. Quand leur source est la vélocité, la dernière attaque encore tenue au clavier ou à la pédale a la priorité. Les destinations de hauteur, volume et panoramique utilisent la vélocité de chaque voix. Un ancien preset qui module la coupure ou la texture par la vélocité peut donc sonner différemment sur les accords.

## Legato et glide dans Jeu 04 — version 0.7.3

Activer **Legato**, maintenir un do, jouer un sol puis relâcher le sol. Le do reprend tant que sa touche est enfoncée. Si plusieurs touches restent enfoncées, la plus récente qui correspond à une région mélodique a la priorité dans chaque couche. On peut aussi lier deux notes en glissant sur le clavier de la façade. **Glissé** règle la constante de temps du portamento exponentiel. À 0 ms, le changement de hauteur est immédiat.

Une région SFZ commune aux deux notes poursuit sa lecture et son enveloppe. Si la note appelle un autre échantillon, celui-ci démarre à sa propre borne de lecture et l’enveloppe de la phrase continue. Les régions superposées glissent ensemble depuis la hauteur atteinte. Le retour sur une touche tenue retrouve sa vélocité et sa sélection de prise. Les frappes à lecture unique, les touches d’articulation et les échantillons de relâchement conservent leurs déclenchements distincts. La pédale CC64 prolonge la dernière note quand on lève tous les doigts.

Le point cyan du graphe indique la vélocité d’entrée et la vélocité appliquée à la note tenue de la couche A. Les deux valeurs sont affichées sous le mode de jeu. Avec l’arpégiateur ou le séquenceur, l’entrée correspond à la vélocité produite par MIDI 07.

## Forme d’onde dans Lecture et Échantillon 02 — version 0.7.2

Jouer une note pour afficher sa région SFZ. Chaque barre de la forme d’onde montre la crête la plus forte des canaux gauche et droit sur cette portion de la région. Les bornes `offset` et `end` du SFZ définissent le début et la fin de l’axe. Les poignées, le curseur de lecture et les marqueurs des grains utilisent ce même axe. Le bouton d’agrandissement conserve la sélection. Glisser les poignées puis rejouer la note pour entendre la découpe.

Pour un fichier en streaming, l’analyse décode la région en arrière-plan avec son propre lecteur. Le pourcentage indique la progression. On peut jouer pendant l’analyse. Le lecteur garde en mémoire jusqu’à douze formes d’onde pendant la consultation de la banque.

## Rack d’effets en version 0.7.1

Ouvrir **Effets 05**. La vue d’ensemble reprend les trois rangées de la façade. Chaque rangée donne accès au bouton marche/arrêt, à trois potentiomètres et aux deux flèches qui déplacent l’insert dans la chaîne. Les flèches du bas parcourent les dix emplacements. Cliquer sur le **nom d’un effet** ouvre tous ses réglages. **Sortie master** ouvre le limiteur placé après le mélange des quatre couches.

Dans la vue détaillée, jouer une note pour voir le spectre de sortie en cyan. L’analyse prend le niveau le plus fort des deux canaux pour chaque fréquence. Dans l’EQ, la courbe violette montre la réponse combinée des huit filtres. Déplacer un point verticalement règle le gain de sa bande de −12 à +12 dB. Un double-clic remet la bande à 0 dB. Les sessions et les fichiers .reborn rappellent les réglages, l’ordre et l’activation des inserts.

Le chorus, le phaser et le flanger oscillent à la fréquence indiquée en hertz. La profondeur du phaser détermine l’amplitude du balayage. Le shimmer transpose de 0 à +12 demi-tons. Ces corrections peuvent modifier le son d’un preset créé en 0.7.0 avec ces effets activés.

## Sample Lab 02 en version 0.6.0

Pour un premier essai, choisir **Nocturne Air**, ouvrir **Échantillon 02**, activer **Granulaire**, puis maintenir le do central. Régler la durée sur 200 %, la taille sur 90 ms, la position aléatoire sur 15 ms et la largeur sur 60 %. Appuyer sur **Gel** pendant la tenue pour immobiliser la lecture, puis relâcher le gel pour reprendre au même endroit.

| Réglage | Fonction |
| --- | --- |
| Granulaire | Active deux grains superposés par voix sur les quatre couches. Désactivé par défaut, notamment dans les anciens projets |
| Gel | Immobilise le curseur principal pendant que les grains continuent. L’enveloppe et la pédale restent actives. Les sons one-shot et les échantillons de relâchement ne sont pas gelés |
| Taille du grain | 10 à 250 ms. Le renouvellement des grains se fait à mi-durée |
| Durée | 25 à 400 % de la durée source à l’intérieur des bornes. 50 % divise la durée par deux. 200 % la double |
| Hauteur | De −24 à +24 demi-tons, en plus de la note MIDI et des autres modulations de hauteur, sans modifier la vitesse de parcours |
| Position aléatoire | Écart maximal de 0 à 200 ms autour du curseur. À zéro, le moteur recherche une portion de forme d’onde similaire pour le raccord |
| Largeur stéréo | Panoramique aléatoire des grains. Zéro conserve l’image stéréo de la source |

Les sept commandes sont automatisables et mémorisées dans les sessions et les fichiers .reborn. Désactiver Granulaire pour retrouver les potentiomètres de découpe classiques. Les poignées de début et de fin restent disponibles sur la forme d’onde. Les changements de découpe prennent effet à la prochaine note. Le bouton Gel active le moteur granulaire si nécessaire.

Les points cyan et violets représentent les positions des deux têtes de lecture par voix dans la région affichée de la couche A, pour huit voix au maximum. Leur intensité suit la pondération et l’enveloppe, leur hauteur suit le panoramique. Les grains sont un effet créatif. Les réglages extrêmes peuvent colorer le timbre ou atténuer les transitoires. La dispersion et les sauts de lecture peuvent solliciter le cache disque. Surveiller GAPS pour la couche A.

## MIDI 07 en version 0.5.0

Pour un premier essai, choisir Aurora Felt puis **MIDI 07**. Sélectionner **Arpégiateur**, accord **Maj7**, ordre **Aller-retour**, division **1/8** et maintenir le do central. Avec la gamme chromatique, on entend do, mi, sol, si, sol, mi. Choisir ensuite **Séquenceur** et **Variation** pour jouer un motif avec des accords.

| Commande | Fonction |
| --- | --- |
| Direct | Jeu au clavier, accords, correction des notes vers la gamme et variation de vélocité. Les anciens projets démarrent dans ce mode |
| Arpégiateur | Une note à chaque pas actif. Ordre montant, descendant, aller-retour ou aléatoire sur une à quatre octaves |
| Séquenceur | Déclenche toutes les notes tenues et leurs accords sur les pas actifs. Le motif s’arrête au relâchement de la dernière touche |
| Horloge | La position et le tempo de la DAW pilotent la grille si disponibles pendant la lecture. À l’arrêt, le motif repart à la première touche. Cliquer sur BPM active le tempo interne de 30 à 300 BPM |
| Pas et division | Glisser Pas de 1 à 32. Choisir la noire, croche, double ou triple croche, ou les triolets de croches et de doubles croches |
| Gate | Durée de 5 à 100 % du pas. Les échantillons one-shot peuvent continuer après la fin de la note |
| Humanisation | Variation de vélocité, avec un léger retard aléatoire des attaques rythmiques après le premier pas |
| Accord et gamme | Les intervalles sont en demi-tons. La correction vers la gamme sélectionnée intervient après construction de l’accord. Deux notes identiques sont réunies |
| Variation | Génère des silences, accents, transpositions et une durée de note. Conserve une fondamentale tous les huit pas. Annuler restaure le motif précédent |

Cliquer sur un numéro pour activer ou couper ce pas. Glisser verticalement sa barre de vélocité (100 = vélocité originale) ou le nombre inférieur (±24 demi-tons). Maj affine le geste et le double-clic rétablit la valeur. Les pas grisés au-delà de la longueur restent mémorisés.

Les notes générées alimentent les quatre couches en interne. Le plugin ne transmet pas de MIDI à une autre piste. Une touche de sélection SFZ dans l’une des banques reste accessible directement et est exclue des notes générées. Les réglages MIDI sont enregistrés avec les presets et projets. Un saut dans la chronologie ou un arrêt du transport en mode rythmique interrompt les notes en cours. Rejouer les notes pour relancer le motif.

## Couches et morphing XY en version 0.4.0

1. Choisir **Couches 06**. A correspond à la banque de la page Lecture. Choisir B, C ou D puis cliquer sur un instrument de la bibliothèque, ou cliquer directement sur le nom dans la rangée. La croix retire une couche secondaire. Les réglages de synthèse et les effets sont partagés, avec un moteur et un cache indépendants par banque.
2. Glisser les valeurs vers le haut ou vers le bas. Maj affine le mouvement et le double-clic rétablit la valeur initiale. **Bas** et **Haut** sont inclusifs. Par exemple, pour séparer basse et piano, régler le haut de A sur B3 et le bas de B sur C4. Les touches de sélection restent utilisables en dehors de la plage.
3. Ajuster le niveau, le panoramique et l’accordage (100 cents par demi-ton). M coupe la couche et S l’écoute en solo. Les voix inaudibles continuent à jouer pour permettre les transitions sur les notes tenues.
4. Activer le pad XY ou glisser directement sur sa surface. A et B occupent les coins supérieurs, C et D les coins inférieurs. La pondération à puissance constante place chaque couche à 50 % au centre. Un coin vide produit du silence. Les deux axes Morph X et Morph Y sont automatisables. Désactiver le morphing pour superposer les sons à leurs niveaux de mixage.
5. Enregistrer un fichier **.reborn** puis choisir **Ouvrir** pour le rappeler. Le preset référence les SFZ des couches et conserve leurs réglages. Si une banque est introuvable, la combinaison précédente reste disponible. Attendre la fin du chargement. Les sessions DAW conservent aussi la bibliothèque, les favoris et la langue. Les anciens projets à un seul instrument sont affectés à A.

Le français est sélectionné à la première ouverture. Le sélecteur Français / English est en haut à droite. Les noms d’instruments, certaines inscriptions de la façade d’origine, les noms de paramètres exposés à la DAW et les diagnostics techniques peuvent rester en anglais. La forme d’onde, le moniteur de streaming et l’affichage des articulations correspondent à A. La limite de polyphonie et le budget de mémoire sont appliqués par couche.

[Compilations et téléchargements](https://github.com/BSM1973/Liberty-SFZ-Reborn/actions/workflows/build.yml)

## Prise en main

1. Ouvrir Standalone ou charger l’instrument sur une piste MIDI. Les paquets de développement sont non signés et non notarisés. macOS propose AU, VST3 et Standalone. Windows propose VST3 et Standalone.
2. Sélectionner un son à gauche et cliquer sur le clavier. Les cinq sons de démonstration sont synthétisés. Le nom des instruments et leur habillage reprennent les cinq captures fournies.
3. Déposer un fichier .sfz ou cliquer sur **Add SFZ reference**. Conserver les échantillons associés à leur emplacement relatif. Pour un essai, récupérer le dossier [Examples](Examples) complet et ouvrir GlassKeys.sfz. Jouer le do central doucement puis fort. Le numéro de région doit changer.
4. Glisser les potentiomètres verticalement, maintenir Maj pour affiner et double-cliquer pour réinitialiser. La hauteur du clic sur le clavier détermine la vélocité. Les flèches près du nom de l’instrument parcourent la bibliothèque filtrée. La molette de la souris fait défiler la liste.
5. Les projets mémorisent les chemins absolus, favoris, commandes et routages. Ils ne contiennent pas les échantillons. Sur un autre ordinateur, recharger le SFZ si nécessaire.

| Page | Fonctions |
| --- | --- |
| Play | Préécoute, ADSR, filtre stéréo global LP24, LP12, HP12 ou BP12 |
| Sample Lab | Agrandissement, début et fin en pourcentage, fondu final, transposition, lecture inversée, boucle et lecture unique. La découpe prend effet à la prochaine note |
| Modulation | LFO à quatre formes, phase, lissage et quatre routages bipolaires vers le filtre, la texture, la hauteur, le volume ou le panoramique |
| Performance | Courbe de vélocité, pression globale, plage de pitch bend, 1 à 64 voix, glide et legato monophonique |
| FX Rack | Dix inserts stéréo réordonnables : saturation, délai ping-pong, réverbération, égaliseur 8 bandes, compresseur, chorus, phaser, flanger, shimmer et bitcrusher. Chaque insert possède ses commandes et son bypass. Le limiteur master protège le signal après le mélange des quatre couches. Les anciennes sessions gardent leur réglage des trois effets d’origine. |

Character agit sur la fréquence du filtre, Motion sur le vibrato, Space sur le mélange de la réverbération et Texture sur la saturation avant le rack. Le clavier reçoit les notes des 16 canaux MIDI. CC1 contrôle la modulation et CC64 la pédale.

## Vérifier l’alternance des prises

Ouvrir **Examples/Alternance.sfz** avec le dossier Mapping et les deux WAV à leur emplacement d’origine. Jouer trois fois le même do à vélocité constante. On entend successivement Soft, Bright et Soft. Jouer un ré entre deux do ne décale pas la séquence du do.

La version 0.2.0 ajoute les fonctions suivantes.

- Lecture des directives `#define` et `#include` sur des lignes séparées. Chaque inclusion est relative au fichier qui la contient et doit rester dans le dossier du SFZ principal ou ses sous-dossiers. Les chemins des échantillons partent du SFZ principal. Limites de 16 niveaux et 16 Mo de texte cumulé.
- Alternance par note MIDI avec `seq_length` et `seq_position`. Les couches de vélocité partagent le même compteur par note.
- Déclenchement de `trigger=release_key` à la levée de la touche et de `trigger=release` à la fin de la tenue par la pédale CC64. Une seule libération différée est mémorisée par note. Les sons de relâchement sont joués une fois.
- Lecture des paramètres `ampeg_attack`, `ampeg_decay`, `ampeg_sustain` et `ampeg_release`. Si une région définit une valeur, le potentiomètre correspondant la multiplie par le rapport entre le réglage courant et sa valeur initiale. Un temps nul défini dans le SFZ reste donc nul. Les autres paramètres suivent la façade directement.

## Version 0.3.0

- Sélectionner plusieurs SFZ dans la boîte de dialogue ou les déposer ensemble sur la fenêtre. Le premier se charge. Les autres restent accessibles dans la bibliothèque. Les flèches suivent la recherche, la catégorie et le filtre des favoris.
- Ouvrir [Articulations.sfz](Examples/Articulations.sfz) avec les deux WAV. Jouer C4, puis D2 et de nouveau C4. Le son passe de Soft à Bright. E2 active un tirage aléatoire entre les deux prises à chaque note. C2 rétablit Soft. Le do central correspond ici au numéro MIDI 60.
- Les touches de sélection sont repérées en violet. La sélection mémorisée est en cyan. Le moteur reconnaît les notes explicitement référencées par sw_last, sw_down et sw_up. Il gère une seule sélection persistante, avec sw_default et sw_label. Les bornes sw_lokey et sw_hikey ne réservent pas les touches intermédiaires.
- Les régions partagent un tirage par note avec lorand et hirand. Un group positif coupe les voix antérieures associées par off_by, en 6 ms ou suivant leur relâchement pour off_mode=normal.

### Streaming disque

Au-delà de 131 072 trames par fichier, le lecteur garde en mémoire les 8 193 premières et les 8 192 dernières trames. Un cache de 24 Mio par banque utilisant le streaming contient trois pages stéréo par tête de lecture, pour deux têtes par voix, avec au plus 64 fichiers ouverts par le décodeur. Les voix inactives sont exclues de la boucle de mixage par échantillon.

Les accès au disque passent par un fil séparé. En temps réel, une page en retard entraîne un silence pour la voix concernée. GAPS compte les trames de voix manquantes et ERR les erreurs de lecture. Les sauts, les boucles internes et les fortes transpositions peuvent demander des pages non préchargées. Lorsqu’un hôte signale un export hors temps réel, le rendu attend les pages. Les indicateurs repartent de zéro au chargement suivant.

## Périmètre SFZ

Le préchargement est limité à 256 millions de valeurs audio par banque. Utiliser de préférence des WAV mono ou stéréo. Les fichiers identiques référencés par le même chemin sont partagés.

Prise en charge partielle des sections control, global, master, group et region. Opcodes implémentés dans [Bank.h](Source/Bank.h) : default_path, sample, key, lokey, hikey, pitch_keycenter, lovel, hivel, volume, pan, transpose, tune, offset, end, loop_mode, loop_start, loop_end.

Les autres opcodes sont ignorés. Les scripts, les articulations complexes et les autres modes de déclenchement peuvent donc produire un rendu incorrect. Le chargement est asynchrone, attendre READY avant de lancer un rendu.

## Compilation

Prévoir CMake 3.22 ou ultérieur, Git, Xcode ou Visual Studio 2022 avec C++. CMake récupère JUCE 8.0.6 au premier lancement.

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
~~~

Les produits se trouvent dans build/Reborn_artefacts/Release. Pour compiler uniquement les tests du moteur, ajouter -DTEST_ONLY=ON à la configuration.
