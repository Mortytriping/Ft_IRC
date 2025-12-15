# Mini IRC Server — Projet de groupe

Ce dépôt contient un serveur IRC minimal implémenté en C++98. Le projet a été réalisé en groupe dans le cadre d'un exercice pédagogique : il couvre la gestion des connexions clients, des canaux, l'échange de messages et un bot simple (`TimeBot`).

**Objectif**
- Fournir un serveur IRC fonctionnel et suffisamment complet pour permettre la connexion de clients (par ex. `weechat`) et l'utilisation basique des commandes IRC.

**Fonctionnalités principales**
- Gestion des connexions TCP et des clients concurrents.
- Gestion des canaux (création, jonction, départ).
- Envoi de messages publics (canal) et privés (privmsg).
- Bot `TimeBot` répondant aux requêtes temporelles.
- Implémentation respectueuse des contraintes C++98 et d'un `Makefile` simple.

**Structure du dépôt**
- `main.cpp` : point d'entrée de l'application.
- `include/` : définitions des classes (`Server.hpp`, `Client.hpp`, `Channel.hpp`, `TimeBot.hpp`, ...).
- `src/` : implémentations (`Server.cpp`, `Client.cpp`, `Channel.cpp`, `TimeBot.cpp`).
- `Makefile` : règles de compilation et cibles (`make`, `make clean`, ...).

**Compilation et exécution**
1. Compiler le projet :

```sh
make
```

Cela produit l'exécutable `ircserv` (voir la variable `NAME` dans le `Makefile`).

2. Lancer le serveur :

```sh
./ircserv [port] [mot_de_passe]
```

Remplacez `[port]` et `[mot_de_passe]` selon votre configuration.

**Connexion depuis un client (ex. `weechat`) / Docker**
- Si vous utilisez un client local, connectez-vous à l'adresse et au port où tourne le serveur.
- Nous avons utilisé `weechat` dans un conteneur Docker pendant le développement. Exemple de commandes :

```sh
# construire l'image Docker pour weechat (optionnel)
docker build -t weechat .
docker run -it weechat bash

# sur la machine hôte : retrouver l'IP (exemple)
ip a | grep 192

# lancer le serveur depuis le dossier du projet
./ircserv 6667 secret

# dans le container weechat :
weechat
/set irc.look.temporary_servers on
/connect <ip>:6667 -password=secret
# puis authentifier le nick/user si nécessaire :
/quote nick MON_NICK
/quote user MON_USER 0 * :MonNomReel
```

Adaptez les commandes selon votre réseau et votre configuration.

**Travail en groupe — Ce que nous avons appris**
- **Protocole et parsing**: comprendre et implémenter le format des messages IRC (préfixes, commandes, paramètres) nous a obligé à concevoir un parser robuste et tolérant aux erreurs.
- **Conception réseau**: mise en place de la gestion des sockets, des acceptations de connexion et du I/O non-bloquant/concurrent (approche événementielle ou thread selon l'implémentation).
- **Architecture logicielle**: séparation claire des responsabilités (`Server`, `Client`, `Channel`, `TimeBot`) et gestion des états (nick, user, modes de canal).
- **Contraintes C++98**: travailler avec une vieille norme nous a appris à être explicites (pas de features modernes), gérer la mémoire manuellement et écrire des API claires.
- **Travail collaboratif**: gestion du code en équipe, conventions de nommage, relectures de code (code review), et répartition des tâches.
- **Debugging et robustesse**: tests manuels avec clients réels (`weechat`), gestion des cas limites (déconnexion brutale, commandes mal formées).

**Contributions**
- Le projet a été développé collectivement par notre equipe de 3 etudiants de 42 Paris.

**Notes finales**
- Le `Makefile` fournit des cibles utiles : `make`, `make clean`, `make fclean`, `make re`.
- Si vous rencontrez des problèmes, commencez par lancer le serveur en mode verbeux (`-g` présent dans les flags) et testez avec un client comme `weechat` ou `irssi`.