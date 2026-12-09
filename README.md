# ESAIP Connect

Messagerie instantanée client/serveur en C++17 / Qt 6 (projet d'école ESAIP), version 1.0.0.

- `esaip-server` : serveur console (TCP, port 5050 par défaut, base SQLite).
- `esaip-client` : application graphique (Qt Widgets).

> ⚠️ **Limite de sécurité** : sans TLS (extension F9), tous les échanges,
> **mots de passe compris**, circulent en clair sur le réseau.
> Utilisez uniquement des comptes fictifs sur un réseau de test.

## Prérequis

- Windows 10/11
- Qt 6.8 (kit **MinGW 64-bit**) avec les outils MinGW 13.1, CMake et Ninja
  (installables via le Qt Online Installer, rubrique *Developer and Designer Tools*).

Les commandes ci-dessous supposent une installation dans `C:\Qt`.

## Compilation

### Avec Qt Creator
Ouvrir `CMakeLists.txt`, choisir le kit *Desktop Qt 6.8.3 MinGW 64-bit*, puis *Compiler*.

### En ligne de commande (PowerShell)
```powershell
$env:PATH = "C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;C:\Qt\6.8.3\mingw_64\bin;$env:PATH"
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64 -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

## Lancement

Avec le `PATH` ci-dessus (pour trouver les DLL Qt). Les exécutables sont
regroupés à la racine de `build/` :
```powershell
.\build\esaip-server.exe
.\build\esaip-client.exe
```

Options du serveur (`.\build\esaip-server.exe --help`) :

| Option | Rôle | Défaut |
|---|---|---|
| `-p`, `--port` | port d'écoute | 5050 |
| `-d`, `--db` | fichier SQLite | `esaip.db` à côté de l'exécutable |
| `-v`, `--version` | affiche la version | |

Le serveur affiche son journal (connexions, comptes créés) dans la console ;
Ctrl+C l'arrête proprement. Lancé depuis Git Bash, définir d'abord
`QT_FORCE_STDERR_LOGGING=1` pour voir ce journal.

## Utilisation

- Créer un compte puis se connecter depuis l'écran d'accueil.
- Rechercher un utilisateur, l'ajouter aux contacts : son statut (en ligne / hors ligne)
  se met à jour en temps réel.
- Cliquer sur un contact pour discuter ; bouton « Rejoindre un salon » pour les salons.
- Commandes dans le champ de saisie : `/msg pseudo texte`, `/join salon`, `/leave salon`, `/quit`, `/help`.

## Livraison (PC sans Qt)

```powershell
powershell -ExecutionPolicy Bypass -File .\deploy.ps1
```
Produit `dist/` (non versionné) : exécutables Release, DLL Qt et MinGW (windeployqt),
guide d'installation et fiche de démonstration. Copier le dossier entier sur le PC cible.

## Documentation

- [docs/guide_installation.md](docs/guide_installation.md) : installation depuis `dist/`,
  pare-feu, connexion entre plusieurs PC, dépannage.
- [docs/fiche_demonstration.md](docs/fiche_demonstration.md) : démonstration pas à pas
  couvrant tous les critères de recette.

Historique (F8) : les messages privés délivrés sont enregistrés dans `esaip.db`
**en clair** ; à l'ouverture d'une conversation, les 50 derniers sont affichés.
Les salons n'ont pas d'historique (ils disparaissent quand le dernier membre part).
Extension F9 (TLS) non réalisée.

> Limite connue : la vérification d'un mot de passe (PBKDF2, 100 000 itérations)
> occupe le serveur environ 0,3 s. C'est voulu (cela ralentit un attaquant), mais
> pendant ce temps les autres clients attendent. Sans gêne pour une classe ;
> 10 connexions *exactement simultanées* feraient attendre la dernière ~3 s.

## Arborescence

| Dossier | Contenu |
|---|---|
| `common/` | Bibliothèque statique partagée : protocole, découpage des lignes, validation |
| `server/` | Serveur TCP, base SQLite, authentification, contacts, salons |
| `client/` | Interface graphique et client réseau |
| `client/resources/logo/` | Logo de l'application : icône Windows `.ico`, versions SVG |
| `cmake/` | Modèle de ressource Windows (icône et informations de version des `.exe`) |
| `tests/` | Tests unitaires et d'intégration (Qt Test) |
| `docs/` | Spécification UML, guide d'installation, fiche de démonstration |
| `deploy.ps1` | Script de livraison (compilation Release + windeployqt → `dist/`) |

## État d'avancement

- [x] Phase 0 : squelette CMake, 3 cibles
- [x] Phase 1 : protocole, LineBuffer, validation
- [x] Phase 2 : serveur, base, inscription / connexion
- [x] Phase 3 : écran de connexion
- [x] Phase 4 : fenêtre principale, contacts, statuts
- [x] Phase 5 : messages privés
- [x] Phase 6 : salons
- [x] Phase 7 : robustesse, style final, livraison
- [x] Extension F8 : historique des messages privés
- [x] Identité visuelle : logo dans l'interface, icône et version des exécutables
- [x] Animations : chargement à la connexion et de l'historique, fondus, bulles glissantes,
      secousse sur erreur (`client/Animations`, `client/Spinner`)
