# Trajets enregistrés

Deux vrais trajets en Nissan Micra K10, enregistrés avec Gigote : route et ville, sans GPS ni date.

| Fichier | Durée | Mesures |
|---|---|---|
| [trajet-1.csv](trajet-1.csv) | 23 min | 24 204 |
| [trajet-2.csv](trajet-2.csv) | 41 min | 43 223 |

Une mesure toutes les 57 ms (17,5 par seconde), sans trou. Séparateur : virgule, décimales : point.
Les fichiers commencent et finissent en roulant : ce ne sont pas des trajets complets.

| Colonne | Contenu |
|---|---|
| `t_s` | temps en secondes depuis le début du fichier |
| `ax_g` `ay_g` `az_g` | accéléromètre, en g, gravité comprise |
| `gx_dps` `gy_dps` `gz_dps` | gyroscope, en degrés par seconde |
| `affiche_droite_g` `affiche_avant_g` | position du point affichée pendant le trajet, en g : la force ressentie (positive vers l'avant au freinage, vers la droite dans un virage à gauche) |

**Axes du capteur dans la voiture**, carte debout, prise USB en haut : X vers le bas, Y vers la gauche, Z vers l'avant.
À l'arrêt, `ax_g` vaut donc environ -0,96.

À savoir avant de s'en servir :

- Le gyroscope n'est pas corrigé : à l'arrêt il affiche environ (-0,7 ; 3,1 ; -0,3) °/s dans le trajet 1 et (-0,3 ; 2,2 ; -0,3) dans le trajet 2, et ce zéro bouge un peu quand la carte chauffe. Le soustraire.
- Les deux capteurs passent par un filtre passe-bas à 4 Hz : les vibrations et les chocs sont adoucis.
- L'accéléromètre lit 0,96 g à l'arrêt au lieu de 1 : pas d'étalonnage d'échelle.
- Pendant les 100 premières secondes du trajet 1, `affiche_avant_g` est faux (jusqu'à 0,18 g) : la carte avait démarré en roulant. Les mesures brutes sont bonnes.
- Les colonnes `affiche_*` viennent des réglages de l'époque (commit `235f5dd`).
