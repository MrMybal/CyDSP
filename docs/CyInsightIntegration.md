# Essai CyInsightLib dans CyDSP

Cette intégration expérimentale instrumente `Gain`, `Biquad`, `RealFft` et
`TimeStretch`, dans leurs fichiers d'implémentation. Les portées couvrent la
préparation, le traitement et les resets disponibles dans ces fichiers.
Les noms commencent par `CyDSP.` ; aucune API audio publique ne change.

`CYDSP_ENABLE_INSIGHT` vaut `OFF` par défaut. Dans ce mode, aucun en-tête,
runtime ou accès réseau CyInsightLib n'est nécessaire pour compiler ou utiliser
CyDSP. Les presets de production conservent leurs bibliothèques statiques et
leurs tests désactivés.

## Dépendance et session

Le [guide amont](https://github.com/MrMybal/CyInsightLib/blob/bc844721f2c1be0d037cc506be4f7d0d921329a4/docs/Integration.md)
recommande une révision figée et un runtime commun. Cet essai utilise sa variante
« installation commune » :
version [0.1.1 (`v0.1.1`)](https://github.com/MrMybal/CyInsightLib/tree/v0.1.1),
épinglée au commit
[`bc844721f2c1be0d037cc506be4f7d0d921329a4`](https://github.com/MrMybal/CyInsightLib/commit/bc844721f2c1be0d037cc506be4f7d0d921329a4),
licence MIT, copyright (c) 2026 Cyberalien.
Les sources et notices originales restent dans la copie amont, sans modification ;
son installation conserve le fichier `share/CyInsightLib/LICENSE` exact.
Il n'y a pas de copie du runtime dans les sources de CyDSP.

Pour une application utilisant CyDSP et Stretch statiques, un runtime commun
statique ou partagé convient. Plusieurs DLL/plugins instrumentés doivent tous
résoudre la même bibliothèque partagée CyInsightLib. Le script teste les deux
variantes sans modifier `BUILD_SHARED_LIBS` dans CyDSP.

L'application crée et arrête `cyi::Session`. Elle effectue `Pump()`, `Read()` et
les opérations de fichiers hors du callback audio. Avec la collecte asynchrone,
le thread collecteur appartient à la session de l'application. Les processeurs
ne possèdent pas de session, ne lancent pas de thread et n'ouvrent pas de fichier.
Fermer les portées et rejoindre les producteurs avant d'arrêter la session ou
de décharger un module instrumenté.

Cet exemple suppose que vous avez installé un paquet CyInsightLib compatible
dans `build/cyinsight-install`. Adaptez `CMAKE_PREFIX_PATH` à votre installation.

```powershell
cmake -S . -B build/insight-debug -G "Visual Studio 17 2022" -A x64 -DCYDSP_ENABLE_INSIGHT=ON "-DCMAKE_PREFIX_PATH=$PWD/build/cyinsight-install"
cmake --build build/insight-debug --config RelWithDebInfo
```

Installer aussi la configuration CyInsightLib correspondant à celle de
l'application, avec le même compilateur/ABI et runtime C++. Le banc automatique
ci-dessous utilise Release x64 et `/MD` partout. Les exports d'un CyDSP instrumenté
appellent `find_dependency(CyInsightLib 0.1.1 CONFIG)` ; ceux d'un CyDSP ordinaire
ne recherchent pas cette dépendance.

Les bibliothèques seules n'enregistrent rien sans session active. L'application
peut utiliser `CYI_FRAME_BEGIN/END` autour des blocs et ses propres `CYI_SCOPE`
pour rattacher les temps CyDSP au travail de l'hôte. Le
[banc d'intégration](../tests/cyinsight/Integration.cpp) donne un exemple complet.

## Rejouer la validation native

Commande explicite depuis la racine du projet, avec CMake et Visual Studio 2022
sous Windows x64 :

```powershell
python scripts/validate_cyinsight.py
```

Le script clone la dépendance dans `build/cyinsight/upstream` et sélectionne
exactement la révision publiée ci-dessus. Il met à jour une ancienne copie propre
dans ce cache, mais refuse de remplacer des modifications locales. Une révision
absente du cache est récupérée depuis GitHub, sauf avec `--offline` ; cette option
autorise le changement de révision uniquement si les objets Git sont déjà présents.
Aucun identifiant n'est écrit dans les sources. Après la première récupération :

```powershell
python scripts/validate_cyinsight.py --offline
```

`--runtime static` ou `--runtime shared` réduit la matrice ; la valeur par défaut
teste les deux. `--cmake CHEMIN` permet de choisir l'exécutable CMake.
Ce script compile et exécute volontairement des programmes natifs. Il n'est
appelé ni par un preset de production, ni par une étape de compilation.

Les sources de dépendance, installations, exécutables, captures et journaux
restent sous `build/cyinsight`, ignoré par Git. `report.json` contient la révision,
les empreintes des sources, les contrôles exécutés et les empreintes des sorties
audio. Les journaux détaillés sont dans `logs/`.

## Tester une mise à jour locale non publiée

Si les dossiers CyDSP et CyInsightLib ont le même dossier parent, lancez la
commande suivante depuis CyDSP. Sinon, adaptez le chemin de `--source-dir`.

```powershell
python scripts/validate_cyinsight.py --source-dir ../CyInsightLib --offline
```

Ce mode copie l'arbre de travail local, y compris les modifications non commitées
et les nouveaux fichiers non ignorés, dans `build/cyinsight-local/source`.
Il ne clone rien, ne sélectionne aucun commit et ne modifie pas le dépôt d'origine.
La copie est vérifiée avant les essais et reste figée pendant leur exécution.
Les répertoires de compilation, installations
et captures sont séparés dans `build/cyinsight-local` ; le rapport est
`build/cyinsight-local/report.json`. La révision réelle, l'état Git et l'empreinte
des fichiers testés sont enregistrés. La validation échoue si la copie testée
change. Si le propriétaire continue à modifier le dossier d'origine, le rapport
l'indique par `upstreamChangedAfterSnapshot` : les résultats portent sur la copie
figée identifiée dans le rapport. Aucun chemin local n'est
imposé aux builds de production, et le mode par défaut garde sa révision publiée.

Les exemples amont sont compilés dans les deux modes ; leur exemple VM est exécuté
par CTest si la version locale le fournit. Le banc détecte à la compilation la
présence de `ScopeToken` et `SiteDesc`, sans exécuter de programme pour ce test.
Avec les nouvelles API, il vérifie un site dynamique préparé hors callback,
un scope explicite suspendu puis repris sur un autre thread, les portées CyDSP
enfants, les temps de suspension, les snapshots et la relecture du format 1.1.
Ces appels producteurs passent l'audit d'allocations ; les wrappers OFF restent
utilisables sans lien runtime. Les configurations instrumentées requièrent
maintenant un package CyInsightLib 0.1.1 ou ultérieur.

La mise à jour des scopes/tracks (0.1.1 dans le dossier local) étend notamment
`Snapshot` et `TraceEvent`. Il faut reconstruire le runtime, le lecteur et leurs
consommateurs avec les mêmes en-têtes : ne pas déployer sa DLL à la place de
l'ancienne auprès de binaires déjà compilés. Les builds isolés du script assurent
cette cohérence pour les essais.

Validation locale du 4 décembre 2026 : version 0.1.1, commit `bc84472`, 78 fichiers
copiés, Windows x64/MSVC Release. Les 21 entrées CTest et 58 étapes passent ;
les nouvelles API sont exercées en ON statique, ON partagé, après installation
et en OFF. Les cinq sorties audio restent identiques à l'empreinte indiquée
ci-dessous. Aucun défaut fonctionnel n'est détecté dans ce périmètre. Le rapport local
est `build/cyinsight-local/report.json` ; la capture de migration entre workers
est `build/cyinsight-local/on-shared/extended.cytrace`.

## Contrôles

| Contrôle | Vérification |
| --- | --- |
| Runtime amont | Tests CyInsightLib, macros désactivées et consommateur installé, en statique et partagé. |
| Application et deux bibliothèques | Portées de l'hôte, du cœur et de Stretch dans la même session ; liens parent/enfant, frames, compteurs et fichier complet relu avec `ReadTrace`. |
| Audio ON/OFF | 128 blocs stéréo de 256 échantillons, float et double ; comparaison exacte des fichiers `samples.bin`, y compris FFT inverse et sortie Stretch. |
| Temps réel | Audit existant des `new/delete` normaux et alignés sur traitement/reset, premier appel producteur sur deux nouveaux threads, mode d'arrondi inchangé, FFT aller-retour et sorties finies. |
| Collecte concurrente | Deux chaînes indépendantes, collecte asynchrone et lectures de snapshots depuis le contrôle ; aucune perte en capacité normale. |
| Capacités | Petit ring saturé et nombre total de threads épuisé ; pertes explicitement signalées, traitement toujours fonctionnel. |
| Cycle de vie | Sessions successives, deuxième session refusée, chemin de capture invalide et traitement sans session. |
| Packages | Hôte complet depuis un CyDSP installé ; consommateur minimal liant seulement `CyDSP::Stretch`, avec dépendance transitive correcte. |
| Mode OFF | Arguments de macros non évalués ; aucune référence runtime dans les deux archives ; package utilisable avec la recherche CyInsightLib interdite. |
| Modules partagés | Exemple amont application + deux DLL en ON/OFF ; un import runtime dans l'application ON et aucun dans les trois modules OFF. |
| Régressions | Suite native CyDSP complète en ON statique, ON partagé et OFF. |
| Production | Configuration ordinaire sans recherche CyInsightLib ; vérifications de sources, provenance, licences, presets et flags ISA/FP. |

Le fichier `on-shared/integration.cytrace` est une capture complète de l'hôte et
des traitements. Le fichier `upstream-modules/multi-module.cytrace` couvre les
deux DLL de démonstration amont. Les captures sont créées dans le répertoire
de test, après lancement explicite du script.

## Résultats et limites

Les résultats détaillés de l'essai CyDSP 0.4.7 du 4 décembre 2026 avec CyInsightLib 0.1.1
épinglée au commit `bc84472`, sont dans `build/cyinsight/report.json`.
Le rapport confirme `sourceMode=pinned` et une copie de travail propre provenant
du dépôt GitHub. La couverture native de cet essai est Windows x64,
MSVC 19.40 Release, Ryzen 9 7900X, CMake 3.31.6. Les 21 entrées CTest et les
58 étapes de cette exécution passent.
Aucun défaut fonctionnel n'a été détecté dans
ce périmètre. ARM, x86, Linux et macOS ne sont pas exécutés par cette matrice.

Les cinq sorties audio (ON statique, ON partagé, leurs consommateurs installés
et OFF) ont la même empreinte SHA-256 :
`9d0eb72eda89d707e3240ab0ec1daafe8be6f9b5eb79a6ec235b13eedd99d967`.
Le mode OFF ne contient aucune référence au runtime dans les deux archives.
Le traitement et le reset passent l'audit d'allocations/libérations C++ décrit
ci-dessous. Les scénarios normaux ne perdent aucun événement ; les tests
volontairement limités signalent respectivement 641 pertes (ring) et 515 pertes
(capacité de threads).

Les pertes provoquées par les tests de capacité sont attendues :
`events_per_thread` doit couvrir le pic d'événements entre deux collectes, et
`max_threads` compte les threads observés sur toute la session. Le remplacement
fréquent de workers peut donc épuiser cette capacité même avec peu de threads
simultanés. Surveiller `dropped`, `oversized`, `live_dropped` et `Snapshot::error`
dans l'application ; leur lecture reste hors du callback.

Les durées médiane/P95 du rapport portent uniquement sur les callbacks, avec
collecte et écriture des sorties hors mesure. Les 64 blocs par précision offrent
une indication de coût, sans constituer un benchmark de latence temps réel ni
une garantie d'absence de deadline manquée. Cette courte mesure est bruitée :
le double OFF est même plus lent que le double ON dans ce relevé ; elle ne permet
pas de chiffrer le surcoût du traçage. Le traçage ajoute horodatages et
atomiques ; les chemins très courts ou les petites tailles de bloc peuvent être
plus sensibles à ce coût. Les paramètres normaux utilisés ici donnent zéro perte.

L'audit Windows intercepte les opérateurs C++ du programme : avec le runtime
statique, il couvre également ses producteurs. Il ne couvre pas les allocations
internes de la DLL, tous les appels CRT/système, les verrous ou les E/S système.
Le chemin producteur de la révision figée a aussi été lu : TLS trivial, rings
préalloués, atomiques vérifiés lock-free et horloge ; les mutex et écritures de
fichiers appartiennent aux opérations de contrôle/collecte. Cette lecture et les
tests ne constituent pas une preuve de temps réel dur sous Windows.
