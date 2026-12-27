# G-mètre

G-mètre de voiture pour Waveshare ESP32-S3-Matrix. Le point part du côté où on se sent poussé (vers le haut au freinage, vers la droite dans un virage à gauche) et passe du vert au rouge. Le bord de la matrice correspond à 0,7 g.

## Montage

1. Fixer la carte solidement, à plat ou debout avec les LED vers l'arrière de la voiture, hors du champ de vision et de la zone des airbags. Dans les deux cas, la garder dans l'axe de la voiture, **sans la tourner vers le conducteur** : avec 25° d'angle, un freinage de 0,5 g affiche aussi 0,2 g sur le côté.
2. La brancher en USB-C, voiture à l'arrêt. Une barre bleue se remplit sur le **bord haut** de l'image : ce bord doit être en haut (carte debout) ou vers l'avant de la voiture (carte à plat). Sinon, tourner la carte et appuyer sur RESET.
3. Après 2 s sans bouger, le point apparaît au centre.

La calibration se refait à chaque démarrage, de préférence sur sol plat : une pente de 10 % décale ensuite le point d'environ 0,1 g. Pour la refaire, appuyer sur RESET à l'arrêt.

Si la carte redémarre en roulant (prise coupée par le Stop & Start, par exemple), appuyer sur RESET une fois arrêté : une calibration faite dans une courbe régulière est acceptée et décale le point.

En roulant, une pente se voit aussi : une montée de 10 % à vitesse constante affiche 0,1 g vers l'arrière. C'est normal, le capteur ne distingue pas une pente d'une accélération.

- La barre bleue repart sans cesse : la carte bouge, ou elle est montée sur le côté. Si c'est le moteur qui vibre, augmenter `STILL_G`.
- Croix violette : le capteur ne répond pas.

## Compiler

```bash
~/.platformio/penv/Scripts/pio.exe run -t upload
~/.platformio/penv/Scripts/pio.exe test -e native   # tests du calcul, sur PC (demande gcc)
```

Le chemin complet est voulu : sous Windows, `pio` seul peut lancer un autre paquet Python du même nom.

Réglages dans `src/main.cpp` : `FULL_G` (sensibilité) et `BRIGHTNESS`. Dans `src/gmath.h` : `STILL_G` (mouvement toléré pendant la calibration).
