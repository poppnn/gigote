# Gigote

G-mètre de voiture pour Waveshare ESP32-S3-Matrix. Le point part du côté où on se sent poussé (vers le haut au freinage, vers la droite dans un virage à gauche) et passe du vert au rouge. Le bord de la matrice correspond à 0,7 g.

**[Installer depuis le navigateur](https://poppnn.github.io/gigote/)** (Chrome ou Edge, sur ordinateur)

[![Voir la vidéo : impression, flash, montage et fonctionnement (1 min 28)](web/video.jpg)](https://poppnn.github.io/gigote/gigote.mp4)

La carte : [Waveshare ESP32-S3-Matrix sur AliExpress](https://s.click.aliexpress.com/e/_bMhPKMT6) (lien affilié).

## Montage

1. Fixer la carte solidement, à plat ou debout avec les LED vers l'arrière de la voiture, hors du champ de vision et de la zone des airbags. Dans les deux cas, la garder dans l'axe de la voiture, **sans la tourner vers le conducteur** : avec 25° d'angle, un freinage de 0,5 g affiche aussi 0,2 g sur le côté, soit 30 % de l'échelle.
2. La brancher en USB-C, voiture à l'arrêt. Une barre bleue se remplit sur le **bord haut** de l'image : ce bord doit être en haut (carte debout) ou vers l'avant de la voiture (carte à plat). Sinon, tourner la carte et appuyer sur RESET.
3. Après 2 s sans bouger, le point apparaît au centre.

La calibration se refait à chaque démarrage, même en pente. Ensuite, chaque arrêt de 2 s remet le point au centre. Pour tout refaire, appuyer sur RESET à l'arrêt.

Si la carte redémarre en roulant (prise coupée par le Stop & Start, par exemple), une calibration faite dans une courbe régulière est acceptée et décale le point. Il se recentre après 3 à 7 s d'arrêt complet, ou tout de suite avec RESET.

En roulant, le gyroscope suit l'inclinaison de la voiture : une montée ou le roulis ne déplacent presque plus le point. Limites : une longue accélération en ligne droite est prise peu à peu pour une pente (environ 0,08 g d'erreur après 10 s), et une courbe aussi, mais seulement après 30 s. Le point revient ensuite peu à peu au centre.

- La barre bleue repart sans cesse : la carte bouge, ou elle est montée sur le côté. Si c'est le moteur qui vibre, augmenter `STILL_G`.
- Croix violette : le capteur ne répond pas.

## Voir les G sur un M5Dial

Gigote envoie aussi les G en Bluetooth, environ 26 fois par seconde. Un [M5Dial Music](https://github.com/poppnn/m5dial-music) les affiche sur sa page **G-meter** : le même point, en plus grand, avec la valeur et le maximum. Il n'y a rien à régler : ouvrir la page, le M5Dial trouve Gigote tout seul. Un seul M5Dial à la fois. Pas encore essayé en voiture.

**Mises à jour sans fil** : le M5Dial met aussi Gigote à jour. Voiture à l'arrêt : sur le M5Dial, Settings › Update, puis ouvrir la page G-meter. La matrice se remplit de bleu (environ une minute), puis Gigote redémarre. Ne pas débrancher ; si l'envoi est coupé, l'ancienne version reste. Les trajets enregistrés ne sont pas touchés, et la mise à jour est refusée pendant un enregistrement : l'arrêter, quitter la page G-meter au moins 6 secondes, puis la rouvrir. Si une nouvelle version plante au démarrage, Gigote remet l'ancienne tout seul.

- Première fois : il faut installer cette version en USB, depuis le navigateur, sans cocher « Erase device » pour garder les trajets.
- Gigote n'accepte de mise à jour que du premier M5Dial qui s'y est connecté. Pour en changer : garder BOOT appuyé 5 s puis relâcher ; Gigote redémarre et accepte le prochain. Pas besoin pour seulement afficher les G.

## Support à imprimer

Dans `support/`, en 3MF et en STL, pour un tableau de bord incliné d'environ 10° vers l'avant de la voiture, à fixer au double face :

- `support-gmetre` : le boîtier, face avant contre le plateau, sans supports, en ASA (PETG à défaut, pas de PLA : il fait chaud derrière un pare-brise).
- `plaque-blanche` : le diffuseur, en deux couleurs : **une seule couche blanche** (0,2 mm) devant, puis une grille noire de 1 mm avec un carré par LED, pour bien les distinguer. Il se glisse par l'arrière avant la carte, face blanche vers l'avant, dans un sens ou dans l'autre.
  - Le 3MF contient les deux couleurs et le réglage « Arachne » des murs fins. À garder en couches de 0,2 mm, première couche comprise.
  - Avec le STL : choisir Arachne comme générateur de murs, et passer du blanc au noir à la deuxième couche.

Les deux pièces vont ensemble : cette version rapproche la carte de la face blanche, pour que les LED se voient mieux. Un ancien boîtier ne convient pas à cette plaque, ni l'inverse. Elle n'a pas encore été imprimée : vérifier la tenue avant de rouler.

Pour coller le socle : dégraisser les deux surfaces, mettre du scotch double face sous tout le socle, poser le boîtier bien droit et appuyer 30 secondes.

## Enregistrer un trajet

1. À l'arrêt, une fois le point au centre, appuyer brièvement sur **BOOT** : au relâcher, une LED bleue s'allume dans le coin en haut à gauche. Rester arrêté encore 5 s, puis rouler.
2. À l'arrêt, rappuyer sur BOOT pour terminer. Couper le contact ne perd rien, mais il faut rappuyer sur BOOT après le redémarrage pour continuer.
3. Brancher la carte au PC, sans autre carte ESP32, et lancer la commande ci-dessous. Elle demande [PlatformIO](https://platformio.org/install), même si la carte a été installée depuis le navigateur, et le projet compilé au moins une fois (voir « Compiler ») :

```bash
~/.platformio/penv/Scripts/python.exe releve.py            # écrit releves/<date>.csv
~/.platformio/penv/Scripts/python.exe releve.py --effacer  # idem, puis vide la mémoire
```

Des trajets déjà enregistrés sont à télécharger dans [`donnees/`](donnees/), avec l'explication des colonnes.

La mémoire contient environ 1 h, tous trajets confondus. Quand elle est pleine, la LED bleue s'éteint. Vider la mémoire une première fois avant de s'en servir. Ne pas appuyer sur BOOT et RESET ensemble : la carte attend alors un flash, il suffit de refaire RESET.

## Compiler

Chaque envoi sur `main` teste, compile et met à jour la page d'installation (`web/`).

```bash
~/.platformio/penv/Scripts/pio.exe run -t upload
~/.platformio/penv/Scripts/pio.exe test -e native   # tests du calcul, sur PC (demande gcc)
~/.platformio/penv/Scripts/python.exe test_releve.py    # test de la récupération des trajets
```

Une version compilée ici s'appelle « dev » : le M5Dial ne la remplace jamais. Pour recevoir les mises à jour sans fil, installer depuis le navigateur.

La correction des pentes et l'enregistrement ont servi en voiture : 64 min de trajets, dans [`donnees/`](donnees/).

Le chemin complet est voulu : sous Windows, `pio` seul peut lancer un autre paquet Python du même nom.

Réglages dans `src/main.cpp` : `FULL_G` (sensibilité) et `BRIGHTNESS`. Dans `src/gmath.h` : `STILL_G` (mouvement toléré pendant la calibration).
