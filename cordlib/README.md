# cordlib

Framework CORD (protocole JSON sur UART) pour LibreRVAC — fork vendored dans ce dépôt.

## Architecture : séparation HAL / protocole (phase 0.5.3)

cordlib est **100 % portable** : aucun fichier de cette bibliothèque ne touche
aux registres du PIC32 (`xc.h`, `plib.h`, `PORTx`/`TRISx`/`LATx` sont interdits
ici — vérifié par grep et par le fait que `make test` compile cordlib avec gcc
sur l'hôte).

La couche d'abstraction matérielle est **`cord_hw.c` / `cord_hw.h`** :

- cordlib exprime ses besoins via des fonctions `hw_*` (`hw_step`,
  `hw_set_motor_throttle`, `hw_get_time_ms`, `hw_process_beeps`, …) ;
- le firmware enregistre des **callbacks** (`set_callback_*`) implémentés dans
  les drivers du dépôt racine (`main.c`, `motors.c`, `sound.c`, `battery.c`, …)
  qui, eux, manipulent les registres PIC32.

```
cord_protocol.c / cord_connection.c / cord_wheels.c ...   (protocole, portable)
        |  hw_*()
        v
cord_hw.c                                                 (HAL = callbacks)
        |  set_callback_*()
        v
main.c + drivers racine (registres PIC32)
```

Conséquence : tout le protocole est testable sur l'hôte via `tests/`
(stubs PIC32 dans `tests/stubs/`), sans hardware.

## Tests

Les anciens tests Perl 6 de `t/` (API morte `hw_set_motor_utilization`) ont été
supprimés en phase 0.5.5. La couverture est assurée par le harnais host du dépôt
racine : `make test` (voir `tests/test_protocol.c`).
