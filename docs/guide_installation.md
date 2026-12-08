# Guide d'installation – ESAIP Connect

Ce guide explique comment installer et lancer ESAIP Connect sur des PC Windows 10/11
**sans Qt installé**, à partir du dossier `dist/`.

> ⚠️ **Sécurité** : les échanges ne sont pas chiffrés (pas de TLS). Les mots de passe
> circulent en clair sur le réseau. Utilisez uniquement des **comptes fictifs** sur un
> **réseau de test** (salle de TP, réseau domestique).

---

## 1. Contenu du dossier `dist/`

| Élément | Rôle |
|---|---|
| `esaip-server.exe` | Serveur (fenêtre console) |
| `esaip-client.exe` | Application de messagerie |
| `Qt6*.dll`, `lib*.dll` | Bibliothèques Qt et MinGW nécessaires |
| `platforms\`, `sqldrivers\`, `styles\`, … | Modules Qt (affichage Windows, pilote SQLite…) |
| `guide_installation.md`, `fiche_demonstration.md` | Ce guide et la fiche de démonstration |

**Copiez le dossier entier** (clé USB, partage réseau, archive zip) : les exécutables ne
fonctionnent pas sans les DLL et sous-dossiers qui les accompagnent. Le même dossier
sert pour le serveur et pour les clients.

Aucune installation n'est nécessaire, ni droits administrateur (sauf pour le pare-feu,
voir § 3).

## 2. Lancer le serveur

Sur **un seul** PC du réseau (le « serveur ») :

1. Double-cliquez sur `esaip-server.exe`. Une console s'ouvre :
   ```
   [2026-12-08 14:00:00] ESAIP Connect - serveur à l'écoute sur le port 5050
   [2026-12-08 14:00:00] Base : C:\...\dist\esaip.db
   [2026-12-08 14:00:00] Ctrl+C pour arrêter.
   ```
2. Laissez cette fenêtre ouverte : fermer la console arrête le serveur.
3. Les comptes sont enregistrés dans `esaip.db`, à côté de l'exécutable. Supprimer ce
   fichier (serveur arrêté) efface tous les comptes et contacts.

Options (depuis une invite de commandes ouverte dans le dossier) :
```
esaip-server.exe --port 6000          (autre port)
esaip-server.exe --db C:\temp\test.db (autre fichier de base)
esaip-server.exe --help
```

### Connaître l'adresse IP du serveur
Dans une invite de commandes du PC serveur : `ipconfig`, puis relevez la ligne
**Adresse IPv4** de la carte réseau utilisée (par exemple `192.168.1.20`).

## 3. Autoriser le port 5050 dans le pare-feu Windows

Nécessaire seulement si des clients se connectent **depuis d'autres PC**.

- **Au premier lancement**, Windows affiche « Le Pare-feu Windows a bloqué certaines
  fonctionnalités… » : cochez **Réseaux privés** puis cliquez sur **Autoriser l'accès**.
- Si la fenêtre n'est pas apparue ou a été refusée, ouvrez **PowerShell en
  administrateur** et exécutez :
  ```powershell
  New-NetFirewallRule -DisplayName "ESAIP Connect" -Direction Inbound -Protocol TCP -LocalPort 5050 -Action Allow -Profile Private
  ```
  (Pour supprimer la règle plus tard : `Remove-NetFirewallRule -DisplayName "ESAIP Connect"`.)
- Le réseau doit être déclaré **privé** dans Windows (Paramètres > Réseau et Internet).
  Sur un réseau public, la règle ci-dessus ne s'applique pas.

## 4. Lancer un client et se connecter

1. Double-cliquez sur `esaip-client.exe`.
2. **Adresse du serveur** :
   - `127.0.0.1` si le serveur tourne sur le même PC ;
   - sinon l'adresse IPv4 relevée au § 2 (ex. `192.168.1.20`).
3. **Port** : `5050` (ou celui choisi au lancement du serveur).
4. Première fois : saisissez un pseudo (3 à 20 caractères : lettres, chiffres, `_`, `-`)
   et un mot de passe (8 caractères minimum), cliquez sur **Créer un compte**, puis sur
   **Se connecter**.

Plusieurs clients peuvent tourner sur le même PC (pratique pour une démonstration),
chacun avec un compte différent : un compte ne peut être connecté qu'une fois à la fois.

## 5. Dépannage

| Message ou symptôme | Cause probable | Solution |
|---|---|---|
| « Serveur injoignable : connexion refusée » | Serveur non lancé, ou mauvais port | Lancer `esaip-server.exe` ; vérifier le port |
| « Le serveur ne répond pas » (après 5 s) | Pare-feu, mauvaise adresse, PC sur des réseaux différents | § 3 ; vérifier l'adresse avec `ping 192.168.1.20` |
| « Adresse du serveur introuvable » | Adresse mal saisie | Saisir l'adresse IPv4 (chiffres) |
| « Ce compte est déjà connecté » | Le même compte est ouvert dans un autre client | Fermer l'autre client ou utiliser un autre compte |
| « Connexion au serveur perdue » | Serveur arrêté ou réseau coupé | Relancer le serveur, puis se reconnecter |
| Console serveur : « Écoute impossible sur le port 5050 » | Un autre programme (ou un 2ᵉ serveur) utilise le port | Fermer l'autre serveur ou utiliser `--port 6000` (et ce port dans les clients) |
| Console serveur : « Base inaccessible » | Dossier en lecture seule (ex. directement sur le CD ou dans `Program Files`) | Copier `dist/` dans un dossier personnel, ou utiliser `--db` |
| Fenêtre « … .dll est introuvable » | Exécutable copié sans le reste du dossier | Copier le dossier `dist/` complet |

## 6. Reconstruire `dist/` depuis les sources (développeurs)

Prérequis : Qt 6.8.3 MinGW 64 bits dans `C:\Qt` (voir `README.md`). À la racine du
projet, dans PowerShell :
```powershell
powershell -ExecutionPolicy Bypass -File .\deploy.ps1
```
Le script compile en mode Release (dossier `build-release/`), copie les deux
exécutables dans `dist/` puis lance `windeployqt` pour y ajouter les DLL nécessaires.
Si Qt est ailleurs : `.\deploy.ps1 -QtRoot D:\Qt`.
