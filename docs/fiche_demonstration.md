# Fiche de démonstration – ESAIP Connect

Démonstration pas à pas (≈ 15 minutes) couvrant tous les critères de recette.
Chaque étape indique **ce qu'on fait** et **ce qu'on doit voir**.

## Préparation (avant l'oral)

- [ ] Dossier `dist/` copié sur le PC de démonstration (voir `guide_installation.md`).
- [ ] Supprimer un éventuel `dist\esaip.db` pour partir d'une base vide.
- [ ] Prévoir **3 clients** : trois fenêtres sur le même PC suffisent (adresse
      `127.0.0.1`), ou trois PC du même réseau (adresse IPv4 du serveur).
- [ ] Comptes fictifs à créer pendant la démo : `alice`, `bob`, `carol`, mot de passe
      `motdepasse` pour les trois.
- [ ] Optionnel : sources compilées pour montrer les tests (`ctest --test-dir build`).

Disposition conseillée de l'écran : console du serveur en haut à gauche, les trois
fenêtres client côte à côte.

---

## 1. Démarrage du serveur

| Action | Résultat attendu |
|---|---|
| Double-cliquer sur `esaip-server.exe` | Console : « serveur à l'écoute sur le port 5050 » et chemin de la base |

## 2. Inscription et connexion (F1, F2)

| Action | Résultat attendu |
|---|---|
| Client 1 : pseudo `alice`, mot de passe `motdepasse`, **Créer un compte** | « Compte créé. Saisissez votre mot de passe pour vous connecter. » |
| Essayer de recréer `Alice` | « Ce pseudo est déjà utilisé » (unicité sans tenir compte de la casse) |
| Pseudo `al` ou mot de passe `court` | Message d'erreur immédiat, rien n'est envoyé |
| Mot de passe `mauvais123`, **Se connecter** | « Identifiants incorrects » ✅ *critère : mauvais mot de passe refusé* |
| Bon mot de passe (pseudo tapé `ALICE`), **Se connecter** | Fenêtre principale « ESAIP Connect - alice » : le pseudo garde sa casse d'origine ✅ *critère : compte créé puis connexion* |
| Client 2 et client 3 : créer et connecter `bob` et `carol` | Idem ; la console du serveur journalise chaque connexion |

*À dire* : le mot de passe n'est jamais stocké : le serveur garde un sel aléatoire et une
empreinte PBKDF2-SHA256 (100 000 itérations).

## 3. Contacts et statut en temps réel (F3, F4)

| Action | Résultat attendu |
|---|---|
| alice : taper `bo` dans la recherche | `bob` apparaît dans les résultats (alice elle-même n'apparaît jamais) |
| Sélectionner `bob`, **Ajouter aux contacts** | « bob a été ajouté à vos contacts » ; bob apparaît avec une **pastille verte** « En ligne » ✅ *critère : contact visible avec statut à jour* |
| alice : ajouter aussi `carol` | Deuxième contact en ligne |
| Client de bob : cliquer **Déconnexion** | Chez alice, en moins d'une seconde : pastille grise « Hors ligne » |
| bob se reconnecte | Chez alice : de nouveau « En ligne » |

## 4. Messages privés (F5, F7)

| Action | Résultat attendu |
|---|---|
| alice : cliquer sur `bob`, écrire « Salut Bob ! », Entrée | Bulle bleue à droite chez alice, avec l'heure |
| Chez bob | Ligne « alice » avec l'aperçu et un **badge 1** (non lu) |
| Chez carol | **Rien** ✅ *critère : reçu uniquement par le destinataire, < 1 s* |
| bob ouvre la conversation | Bulle grise à gauche, badge remis à zéro, séparateur « Aujourd'hui » |
| bob : `/msg alice Réponse par commande` | Le message part et la conversation s'ouvre |
| alice écrit `<b>gras</b>` | Le texte s'affiche tel quel (jamais interprété comme du HTML) |
| bob se déconnecte ; alice lui écrit | Avis « Cet utilisateur est hors ligne », aucune bulle |
| alice se déconnecte puis se reconnecte, ouvre la conversation avec bob | Les messages précédents réapparaissent (historique F8) |

## 5. Salons (F6)

| Action | Résultat attendu |
|---|---|
| alice : `/join reseau` | Ligne `#reseau` ouverte, en-tête « 1 membre : alice », bouton « Quitter le salon » |
| bob : bouton **Rejoindre un salon**, saisir `reseau`, **Rejoindre** | En-tête chez alice : « 2 membres : alice, bob » |
| carol : `/join RESEAU` | Même salon (nom mis en minuscules) : « 3 membres » chez tous |
| carol : « Bonjour à tous » | Bulle chez les trois, avec le nom **carol** au-dessus chez alice et bob ✅ *critère : message de salon reçu par tous ses membres* |
| bob : **Quitter le salon** | La ligne disparaît chez bob ; « 2 membres » chez alice et carol |
| carol : `/leave reseau` | Même effet que le bouton : « 1 membre : alice » chez alice |

## 6. Commandes (critère `/join`, `/msg`, `/quit`)

| Action | Résultat attendu |
|---|---|
| Taper `/help` | Liste des commandes |
| Taper `/danse` | « Commande inconnue : /danse » suivi de l'aide ✅ |
| Taper `/msg bob` (sans texte) | « Usage : /msg pseudo texte » |
| Taper `/quit` | Retour à l'écran de connexion « Vous êtes déconnecté. » ✅ |

## 7. Robustesse

| Action | Résultat attendu |
|---|---|
| Fermer brutalement un client (Gestionnaire des tâches > Fin de tâche sur `esaip-client.exe`) | Serveur toujours en marche ; les contacts voient « Hors ligne », les membres de ses salons voient son départ ✅ *critère : fermeture brutale sans plantage* |
| Envoyer des données invalides (script ci-dessous) | Erreurs `BAD_FORMAT`, puis connexion fermée pour la ligne trop longue ; serveur toujours en marche ✅ *critère : JSON invalide, champ manquant, ligne trop longue* |
| Fermer la console du serveur | Chez chaque client : retour à l'écran de connexion « Connexion au serveur perdue… » |

Script à coller dans PowerShell (serveur lancé sur le même PC) :
```powershell
$c = New-Object System.Net.Sockets.TcpClient("127.0.0.1", 5050)
$s = $c.GetStream()
$w = New-Object System.IO.StreamWriter($s); $w.AutoFlush = $true
$r = New-Object System.IO.StreamReader($s)
$w.Write("pas du json`n");          $r.ReadLine()   # JSON invalide
$w.Write('{"type":"login"}' + "`n"); $r.ReadLine()   # champs manquants
$w.Write(('a' * 20000) + "`n")                       # ligne de 20 Ko (> 16 Ko)
try { if ($null -eq $r.ReadLine()) { "connexion fermée par le serveur" } } catch { "connexion fermée par le serveur" }
$c.Close()
```

## 8. Charge : 10 clients (critère « au moins 10 clients »)

Deux possibilités :
- lancer 10 fois `esaip-client.exe` avec 10 comptes (`user0` … `user9`) ;
- ou montrer les tests automatiques qui le vérifient (voir § 9) : `tenClientsAtOnce`
  (10 connexions simultanées) et `tenClientsInOneRoom` (10 clients écrivent en même temps
  dans un salon, chacun reçoit les 10 messages).

## 9. Tests automatiques (si les sources sont disponibles)

```powershell
ctest --test-dir build --output-on-failure
```
Attendu : `100% tests passed` (12 programmes de test : protocole, découpage des lignes,
validation, mots de passe, base, serveur, salons, client réseau, interface…).

## 10. Livraison sans Qt (critère « PC Windows sans Qt »)

Montrer que `dist/` fonctionne sur un PC où Qt n'est pas installé (ou rappeler que
toute la démonstration ci-dessus tourne depuis `dist/`).

---

## Récapitulatif des critères de recette

| Critère | Étape |
|---|---|
| Compte créé puis connexion ; mauvais mot de passe refusé | 2 |
| Au moins 10 clients connectés simultanément | 8 |
| Contact ajouté visible avec un statut à jour | 3 |
| Message privé reçu uniquement par son destinataire, < 1 s | 4 |
| Message de salon reçu par tous ses membres | 5 |
| `/join`, `/msg`, `/quit` ; commande inconnue → aide | 4, 5, 6 |
| Fermeture brutale d'un client sans plantage du serveur | 7 |
| JSON invalide, champ manquant, ligne trop longue sans plantage | 7 |
| Charte de couleurs respectée | toutes (bleu `#3978bb`, bleu clair `#81a4d0`, fond `#010101`) |
| Exécutables fonctionnels sur un PC sans Qt | 10 |

## Limites à annoncer

- Pas de chiffrement (TLS = extension F9) : mots de passe en clair sur le réseau.
- Historique (F8) : messages privés stockés en clair dans `esaip.db` ; pas d'historique
  pour les salons.
- Salons non persistants : ils disparaissent quand le dernier membre part.
