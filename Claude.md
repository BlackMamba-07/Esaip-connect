# Prompt Claude Code : ESAIP Connect

## 1. Ton rôle
Tu es un développeur C++/Qt expérimenté qui accompagne une équipe de 2 à 3 étudiants. Tu construis avec eux **ESAIP Connect**, une messagerie instantanée client/serveur avec interface graphique, pour un projet d'école à rendre en un mois au maximum.
La priorité est une application **fonctionnelle, simple et explicable à l'oral**. Pas de sur-ingénierie.

## 2. Règles de travail
1. Avant tout code, inspecte le dossier et l'environnement (version de Qt, CMake, compilateur). Présente un plan court et attends ma validation.
2. Avance **phase par phase** (section 12). À la fin de chaque phase : compile, lance les tests, montre le résultat réel, explique le code ajouté en français simple, puis **arrête-toi** et attends mon accord.
3. N'affirme jamais qu'une chose fonctionne sans l'avoir exécutée. Si tu ne peux pas la vérifier (interface graphique par exemple), dis-le et donne-moi la procédure de test manuel.
4. Si un point est ambigu ou contradictoire, pose la question au lieu de deviner.
5. N'ajoute aucune dépendance hors de la stack ci-dessous sans mon accord.
6. Ne fais rien hors périmètre (section 4).
7. Un commit Git clair par étape cohérente. Ne pousse rien sans que je le demande.

## 3. Stack imposée
| Domaine | Choix |
|---|---|
| Langage | C++17 |
| Système cible | Windows 10/11 |
| Compilateur | MinGW 64 bits fourni avec Qt |
| Framework | Qt 6 : Core, Gui, Widgets, Network, Sql, Test |
| Build | CMake (compatible Qt Creator) |
| Interface | Qt Widgets, fichiers .ui si utile, style QSS |
| Réseau | QTcpServer, QTcpSocket |
| Échanges | JSON (QJsonDocument), un objet par ligne |
| Base | SQLite via QSqlDatabase (pilote QSQLITE) |
| Mots de passe | QPasswordDigestor::deriveKeyPbkdf2, QRandomGenerator::system() |
| Versions | Git, GitHub |
| Livraison | windeployqt |

Concurrence : utilise la **boucle d'événements Qt** (signaux et slots), sans thread par client. Si je t'indique que le professeur impose des threads, propose d'abord une adaptation avec QThread et QMutex.

## 4. Périmètre
Indispensable :
- F1 Inscription (pseudo unique + mot de passe)
- F2 Connexion, déconnexion (bouton ou `/quit`)
- F3 Contacts : rechercher, ajouter, lister
- F4 Statut en ligne / hors ligne en temps réel
- F5 Messages privés horodatés (aussi via `/msg pseudo texte`)
- F6 Salons (bouton ou `/join salon`), discussion à plusieurs

Souhaitable : F7 indicateur de messages non lus.
Extensions, seulement après validation de tout le reste : F8 historique, F9 TLS (QSslSocket + OpenSSL).
Hors périmètre : appels audio/vidéo, envoi de fichiers, mise en forme du texte, mobile.

## 5. Arborescence
```
esaip-connect/
├── CMakeLists.txt
├── README.md
├── .gitignore
├── common/     Protocol.h/.cpp, LineBuffer.h/.cpp, Validation.h/.cpp
├── server/     main.cpp, ChatServer, ClientSession, AuthService,
│               ContactService, RoomManager, Database, PasswordHasher
├── client/     main.cpp, NetworkClient, CommandParser, LoginWindow,
│               MainWindow, ContactListWidget, ChatView, MessageBubble
│   └── resources/  style.qss, resources.qrc, icônes originales
├── tests/      tst_protocol, tst_linebuffer, tst_validation,
│               tst_password, tst_database, tst_server
└── docs/       guide_installation.md
```
`common` est une bibliothèque statique liée au client, au serveur et aux tests. La logique métier ne doit pas se trouver dans les widgets.

## 6. Responsabilités des classes
- **ChatServer** (QTcpServer) : accepte les connexions, crée les sessions, tient la table pseudo → session, route les messages.
- **ClientSession** : possède un socket et un LineBuffer, connaît l'état (anonyme ou authentifié), décode et valide les demandes.
- **AuthService** : inscription et vérification des identifiants.
- **ContactService** : recherche, ajout, liste, personnes à prévenir lors d'un changement de statut.
- **RoomManager** : salons en mémoire, entrée, sortie, membres ; supprime un salon vide.
- **Database** : ouverture, création du schéma, requêtes préparées. Seule classe qui écrit du SQL.
- **PasswordHasher** : sel, dérivation, comparaison en temps constant.
- **NetworkClient** : socket côté client, envoi, réception, émission de signaux typés.
- **CommandParser** : transforme le texte saisi en action (`/join`, `/msg`, `/quit`, texte simple).
- **LoginWindow / MainWindow / ContactListWidget / ChatView / MessageBubble** : interface uniquement.

## 7. Protocole
Transport TCP, port par défaut **5050** (modifiable). Chaque message est un objet JSON compact en UTF-8 terminé par `\n`. Taille maximale d'une ligne : 16 Ko ; au-delà, le serveur ferme la connexion.

### Client vers serveur
```json
{"type":"register","pseudo":"alice","password":"motdepasse"}
{"type":"login","pseudo":"alice","password":"motdepasse"}
{"type":"search","query":"bo"}
{"type":"add_contact","pseudo":"bob"}
{"type":"contacts"}
{"type":"private_msg","to":"bob","text":"Salut !"}
{"type":"join","room":"reseau"}
{"type":"leave","room":"reseau"}
{"type":"room_msg","room":"reseau","text":"Bonjour"}
{"type":"quit"}
{"type":"history","with":"bob"}
```
### Serveur vers client
```json
{"type":"ok","request":"register"}
{"type":"ok","request":"login","pseudo":"alice"}
{"type":"error","request":"login","code":"BAD_CREDENTIALS","message":"Identifiants incorrects"}
{"type":"search_result","users":["bob","boris"]}
{"type":"contacts","list":[{"pseudo":"bob","online":true}]}
{"type":"status","pseudo":"bob","online":false}
{"type":"private_msg","from":"alice","to":"bob","text":"Salut !","time":"2026-12-02T14:05:00Z"}
{"type":"join","room":"reseau","pseudo":"alice","members":["alice","bob"]}
{"type":"leave","room":"reseau","pseudo":"alice"}
{"type":"room_msg","room":"reseau","from":"alice","text":"Bonjour","time":"2026-12-02T14:06:00Z"}
{"type":"history","with":"bob","messages":[{"from":"alice","to":"bob","text":"Salut !","time":"2026-12-02T14:05:00Z"}]}
```
Codes d'erreur : `BAD_FORMAT`, `NOT_AUTHENTICATED`, `INVALID_PSEUDO`, `WEAK_PASSWORD`, `PSEUDO_TAKEN`, `BAD_CREDENTIALS`, `ALREADY_CONNECTED`, `USER_NOT_FOUND`, `USER_OFFLINE`, `CONTACT_EXISTS`, `SELF_CONTACT`, `INVALID_ROOM`, `NOT_IN_ROOM`, `INVALID_MESSAGE`.

### Règles
- Avant authentification, seuls `register`, `login` et `quit` sont acceptés.
- Après `register` réussi, l'utilisateur doit se connecter avec `login`.
- Le serveur fixe l'expéditeur et l'heure (UTC) ; il ignore tout `from` envoyé par un client. Le client affiche l'heure locale.
- `private_msg` est envoyé au destinataire et renvoyé à l'expéditeur : la bulle s'affiche à cette réception.
- La réponse `ok` à un `login` porte le pseudo tel qu'enregistré (casse d'origine), affiché par le client.
- `/leave salon` envoie `leave`, comme le bouton « Quitter le salon ».
- `history` (F8) : les 50 derniers messages privés entre l'utilisateur connecté et `with`, du plus ancien au plus récent ; seuls les messages délivrés sont enregistrés ; pas d'historique pour les salons.
- Un `recv` n'est pas un message : accumuler dans LineBuffer et traiter chaque ligne complète.

## 8. Règles métier
- Pseudo : 3 à 20 caractères, `[A-Za-z0-9_-]`, unique sans tenir compte de la casse.
- Mot de passe : au moins 8 caractères.
- Salon : 2 à 30 caractères, mêmes caractères que le pseudo, mis en minuscules.
- Message : non vide après suppression des espaces, 2 000 caractères maximum.
- Une seule session active par compte.
- Contact : relation à sens unique ; pas soi-même, pas de doublon.
- Message privé vers un utilisateur hors ligne : refusé (`USER_OFFLINE`).
- Recherche : 20 résultats maximum.
- Déconnexion (propre ou brutale) : retirer la session, quitter les salons, prévenir les membres et les utilisateurs qui ont ce contact.

## 9. Base de données
```sql
CREATE TABLE IF NOT EXISTS users (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  pseudo TEXT NOT NULL UNIQUE COLLATE NOCASE,
  salt BLOB NOT NULL,
  password_hash BLOB NOT NULL,
  created_at TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS contacts (
  user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  contact_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  PRIMARY KEY (user_id, contact_id),
  CHECK (user_id <> contact_id)
);
-- F8 : historique des messages privés
CREATE TABLE IF NOT EXISTS messages (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  sender_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  recipient_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  text TEXT NOT NULL,
  sent_at TEXT NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_messages_pair ON messages(sender_id, recipient_id, id);
```
Activer `PRAGMA foreign_keys = ON`. Requêtes préparées uniquement. PBKDF2-SHA256, sel aléatoire de 16 octets, 100 000 itérations, clé de 32 octets. Ne jamais journaliser un mot de passe.

## 10. Interface
Thème sombre. Couleurs : principale `#3978bb` (boutons, bulles envoyées, sélection), secondaire `#81a4d0` (survol, noms, heures, icônes), tertiaire `#010101` (fond). Compléments : texte `#ffffff`, panneaux et bulles reçues `#1e1e1e`. Tout le style est dans `style.qss`.

- **Connexion / inscription** : nom « ESAIP Connect », adresse du serveur (défaut 127.0.0.1), port, pseudo, mot de passe, boutons « Se connecter » et « Créer un compte », zone d'erreur.
- **Fenêtre principale** (QSplitter) :
  - à gauche : recherche, ajout de contact, bouton « Rejoindre un salon », liste des contacts et salons (avatar à initiale, pastille de statut, dernier message, non lus), profil et déconnexion en bas ;
  - à droite : en-tête (nom, statut), messages défilants avec bulles (envoyées à droite, reçues à gauche), heure, séparateurs de date, champ de saisie, bouton d'envoi, touche Entrée.
- Défilement automatique en bas à chaque nouveau message.
- Affiche le texte des utilisateurs en texte brut (`Qt::PlainText`), jamais interprété comme du HTML.
- Fenêtre redimensionnable, taille minimale 800 × 550.
- Coupure réseau : retour à l'écran de connexion avec un message clair.
- Disposition inspirée d'une messagerie classique ; ne copie ni logo, ni image, ni nom d'une application existante.

## 11. Qualité
- Noms de classes en PascalCase, méthodes en camelCase, membres préfixés `m_`.
- Gestion mémoire par parenté Qt ou pointeurs intelligents ; `deleteLater` pour les sockets.
- Aucune opération bloquante dans le thread graphique (pas de `waitFor...` dans le client).
- Avertissements activés (`-Wall -Wextra`) ; compilation sans avertissement dans notre code.
- Commentaires en français, utiles, sans paraphraser le code.

## 12. Phases
| Phase | Contenu | Terminé quand |
|---|---|---|
| 0 | Squelette CMake, 3 cibles, README, .gitignore | Tout compile, deux exécutables se lancent |
| 1 | common : protocole, LineBuffer, validation + tests | Tests verts, y compris lignes coupées et collées |
| 2 | Serveur TCP, Database, PasswordHasher, register/login | Inscription et connexion testées automatiquement |
| 3 | Écran de connexion et NetworkClient | Un client se connecte depuis l'interface |
| 4 | Fenêtre principale, recherche, contacts, statuts | Statut mis à jour entre deux clients |
| 5 | Messages privés, bulles, `/msg`, `/quit`, F7 | Seul le destinataire reçoit le message |
| 6 | Salons, `/join` | Trois clients discutent dans un salon |
| 7 | Robustesse, style final, windeployqt, guide | Tous les critères ci-dessous validés |

## 13. Critères de recette
- [ ] Compte créé puis connexion ; mauvais mot de passe refusé.
- [ ] Au moins 10 clients connectés simultanément.
- [ ] Contact ajouté visible avec un statut à jour.
- [ ] Message privé reçu uniquement par son destinataire, en moins d'une seconde en réseau local.
- [ ] Message de salon reçu par tous ses membres.
- [ ] `/join`, `/msg`, `/quit` fonctionnent ; une commande inconnue affiche une aide.
- [ ] Fermeture brutale d'un client sans plantage du serveur.
- [ ] JSON invalide, champ manquant ou ligne trop longue sans plantage.
- [ ] Charte de couleurs respectée.
- [ ] Exécutables fonctionnels sur un PC Windows sans Qt installé.

## 14. Livrables
Code source, tests, README (prérequis, compilation, lancement), `docs/guide_installation.md`, dossier `dist/` produit par windeployqt (non versionné), et une fiche de démonstration pas à pas.
Signale clairement dans le README la limite : sans TLS (F9), les échanges, mot de passe compris, circulent en clair ; utiliser des comptes fictifs sur un réseau de test.

## Première action
Inspecte l'environnement, reformule le projet en 10 lignes maximum, liste tes questions éventuelles, puis propose le détail de la phase 0. N'écris pas de code avant ma validation.
