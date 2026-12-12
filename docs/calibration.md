# Calibration de l'odométrie (Phase 2)

L'odométrie (`odometry.c`) dépend de trois constantes de `params.h`,
actuellement des **valeurs provisoires** à mesurer sur le robot :

| Constante | Valeur actuelle | Méthode de mesure |
|---|---|---|
| `WHEEL_RADIUS` | 0.06 m | Diamètre de la roue motrice / 2 (pied à coulisse). |
| `WHEEL_GAP` | 0.3 m | Entraxe des deux roues motrices (points de contact au sol). |
| `WHEEL_ENCODER_TICKS_PER_REV` | 24 | Compter les ticks CORD sur un tour de roue complet (marquer la roue, `{"c":"position"}` ou compteur de ticks). |

## Procédure recommandée (résultats à noter ici)

1. **Ligne droite de 2 m** : pousser le robot droit sur 2 m, lire `{"c":"position"}`.
   - Erreur sur x → corriger `WHEEL_ENCODER_TICKS_PER_REV` (échelle).
   - y non nul → corriger `WHEEL_GAP` proportionnellement (le robot dérive en arc).
2. **Rotation de 360° sur place** : tourner de 2π, lire theta.
   - Erreur → ajuster `WHEEL_GAP` (sensibilité angulaire).
3. **Carré de 1 m** : 4 côtés + 4 rotations de 90° ; l'erreur de retour au point de départ synthétise les deux constantes.
4. **Dérive sur 5 m** (critère d'acceptation < 5 %) : refaire la ligne droite de 5 m.

## Gyroscope (2.6)

Le CruizCore R1050K (`imu.c`, alim PF7) fournira le taux de lacet pour
borner la dérive angulaire de l'odométrie. En attente : identification des
broches UART + baud sur le robot (voir `docs/audit-hardware.md`).

## Résultats mesurés

| Date | WHEEL_RADIUS | WHEEL_GAP | TICKS_PER_REV | Dérive 5 m | Remarques |
|---|---|---|---|---|---|
| — | 0.06 (provisoire) | 0.3 (provisoire) | 24 (provisoire) | — | à mesurer sur le hardware |
