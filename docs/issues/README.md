# Suivi des phases par issues

Le tracker d'issues GitHub du dépôt (`Aksou/librervac-sr8730`) est **indisponible dans l'environnement agent** (l'API de mutation retourne 403 — création d'issues et activation du tracker bloquées). En attendant une réactivation manuelle côté GitHub (Settings → Features → Issues), le suivi est assuré par les fichiers Markdown de ce répertoire, au format issue (frontmatter + checklist).

Dès que le tracker est réactivé, convertir chaque fichier en issue GitHub (titre, labels, checklist) et fermer ce répertoire.

## Index

| Phase | Fichier | Priorité | Bloquée par | État |
|---|---|---|---|---|
| 0.5 — Assainissement & sécurité | [`phase-0.5-assainissement.md`](phase-0.5-assainissement.md) | **P1** | Phase 0 ✅ | À faire |
| 2 — Capteurs et odométrie | [`phase-2-capteurs-odometrie.md`](phase-2-capteurs-odometrie.md) | **P1** | Phase 0.5 (0.5.6) | À faire |
| 3 — Navigation intelligente | [`phase-3-navigation.md`](phase-3-navigation.md) | P2 | Phase 2 | À faire |
| 5 — Finalisation | [`phase-5-finalisation.md`](phase-5-finalisation.md) | P3 | Phases 2-3 | À faire |
| 1 — WiFi & contrôle à distance | [`phase-1-wifi-controle.md`](phase-1-wifi-controle.md) | P1 (**dépriorisée**) | Phase 0.5 | À faire |
| 4 — Cartographie permanente | [`phase-4-cartographie.md`](phase-4-cartographie.md) | P2 (**dernière**) | Phases 1 + 2 | À faire |

## Ordre d'exécution retenu (décision porteur)

```
Phase 0 ✅ → Phase 0.5 → Phase 2 → Phase 3 → Phase 5 → Phase 1 (WiFi, dépriorisée) → Phase 4 (cartographie, dernière)
```

La Phase 0.5 est le **levier stratégique** : watchdog + robustesse avant toute extension. Les Phases 2→3 mènent à l'autonomie intelligente. La **Phase 1 (WiFi) est dépriorisée** (elle passe après la Phase 5) et la **Phase 4 (cartographie permanente) est la dernière**, après les Phases 5 et 1. Les numéros de phase restent des identifiants stables.
