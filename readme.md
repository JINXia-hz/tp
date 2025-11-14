# Projet Progammation Réseaux - Serveur de Jeu Awalé
**Cours:** Progammation Réseaux (4-IF)  
**Étudiant:** JIN Xia

## 1. Fonctionnalités Implémentées

Ce projet implémente un serveur de jeu Awalé fonctionnel avec une architecture client/serveur.

* **Serveur Multi-threadé** : Le serveur utilise `pthread` pour gérer chaque client dans un thread dédié, permettant de multiples connexions simultanées.
* **Persistance (Base de Données)** : Utilisation d'une base de données **SQLite** (`awale.db`) pour stocker les informations des utilisateurs (y compris leur score ELO) et l'historique des parties.
* **Gestion des Utilisateurs** : Connexion (`LOGIN:`) qui crée un utilisateur s'il n'existe pas. Le serveur maintient une liste des utilisateurs actifs (`active_users`).
* **Système de Matchmaking** : Les joueurs peuvent voir les utilisateurs connectés (`GET_USERS`) et les parties en cours (`GET_GAMES`). Ils peuvent se défier (`CHALLENGE:`), accepter (`ACCEPT:`) ou refuser (`DECLINE:`) les défis.
* **Moteur de Jeu Awalé Complet** : La logique du jeu Awalé est entièrement implémentée, y compris la validation des mouvements (`is_valid_move`), la capture des graines et la détection de fin de partie.
* **Gestion de Partie** : Le serveur gère l'état de chaque partie (plateau, tour du joueur). Les mouvements (`MOVE:`) sont validés, exécutés, et le nouvel état est diffusé aux deux joueurs.
* **Système ELO** : Un classement ELO est mis à jour après chaque partie terminée (victoire, défaite ou match nul) pour les deux joueurs.
* **Mode Spectateur** : Les utilisateurs peuvent rejoindre une partie en cours en tant que spectateur (`SPECTATE:`) et recevoir les mises à jour du plateau.
* **Chat** : Un système de chat est disponible (`CHAT:`), permettant une communication globale (dans le "lobby") ou privée (entre les joueurs et les spectateurs d'une même partie).
* **Gestion des Déconnexions** : Gère proprement la déconnexion d'un client, le retire des utilisateurs actifs et, s'il était en jeu, met fin à la partie, notifie l'adversaire et met à jour le ELO (compté comme un abandon).

## 2. Comment Exécuter

### Prérequis

Assurez-vous d'avoir `make`, `gcc` et les bibliothèques de développement `sqlite3` et `pthread` installés.

Sur un système Debian/Ubuntu, vous pouvez les installer avec :
```bash
sudo apt-get update
sudo apt-get install build-essential libsqlite3-dev
```

### Compilation

Pour compiler le serveur et le client, exécutez simplement la commande `make` à la racine du projet :
```bash
make
```
Cela générera deux exécutables : `awale_server` et `awale_client`.

### Exécution

Vous aurez besoin de deux terminaux.

1.  **Terminal 1 : Lancer le Serveur**
    Le serveur prend le numéro de port en argument.
    ```bash
    ./awale_server 8080
    ```
    Le serveur va démarrer, initialiser la base de données `awale.db` (s'il n'existe pas) et attendre les connexions.

2.  **Terminal 2 (et suivants) : Lancer le(s) Client(s)**
    Le client se connecte à `127.0.0.1` et prend le même port en argument.
    ```bash
    ./awale_client 8080
    ```
    Vous pouvez lancer plusieurs clients de cette manière.

### Nettoyage

Pour supprimer les fichiers binaires et la base de données `awale.db`, utilisez la commande :
```bash
make clean
```

## 3. Protocole Applicatif (Commandes Client)

Voici les commandes que le client peut envoyer au serveur (via l'invite `Enter message:`) :

* `LOGIN:<username>` : Se connecter ou créer un compte.
* `GET_USERS` : Lister tous les utilisateurs connectés.
* `GET_GAMES` : Lister toutes les parties en cours.
* `CHALLENGE:<username>` : Défier un utilisateur de la liste.
* `ACCEPT:<username>` : Accepter un défi reçu.
* `DECLINE:<username>` : Refuser un défi reçu.
* `MOVE:<pit_index>` : Jouer un coup (index de 0 à 5 pour votre côté du plateau).
* `CHAT:<message>` : Envoyer un message (global si dans le lobby, spécifique à la partie si en jeu).
* `SPECTATE:<username>` : Observer la partie d'un joueur (en utilisant le nom de P1 ou P2).
* `QUIT_GAME` : Abandonner la partie en cours et retourner au lobby.
* `STOP_SPECTATE` : Arrêter d'observer une partie et retourner au lobby.

## 4. Utilisation des Outils IA

Conformément aux exigences du cours, voici comment les outils d'IA ont été utilisés dans ce projet :

* **GitHub Copilot(dans Vscode)** : J'ai utilisé les fonctionnalités d'auto-complétion et de suggestion de code intégrées. Celles-ci ont été utiles pour accélérer la saisie du code standard.

* **Gemini** : J'ai utilisé Gemini comme un assistant de débogage et d'apprentissage :
    * **Compréhension des API** : J'ai posé des questions sur l'utilisation de bibliothèques spécifiques, notamment l'API C de `sqlite3`.
    * **Débogage** : Lorsque je rencontrais des erreurs de compilation ou des bugs logiques, je fournissais le code et le message d'erreur à l'IA pour m'aider à identifier la cause racine.
    * **Raffinement** : J'ai demandé à l'IA de reformuler certaines parties de mon code pour améliorer la lisibilité.

* **Rédaction de la Documentation** : Ce fichier `README.md` a lui-même été généré par l'IA, en se basant sur l'ensemble des fichiers de code fournis et mes directives, afin de documenter le projet de manière claire et complète.