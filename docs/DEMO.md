# Démonstration AutoTranslate

## Avant la soutenance

1. Depuis un clone préparé avec accès Internet, exécuter `make run` une fois afin que Python et les modèles Argos soient installés dans les caches locaux.
2. Vérifier `make doctor`, puis `make test` et `make test-integration`.
3. Pour la présentation hors ligne, laisser le cache `.venv/` et `.runtime/` en place. Ne pas exécuter `make clean` comme opération de préparation : il ne supprime que `build/`.

## Déroulé

1. Lancer `make run` et choisir Français → Vietnamien.
2. Saisir `Bonjour` : aucune requête automatique n'est envoyée, car le point manque.
3. Ajouter `.`. Après la courte pause de traitement, la traduction apparaît sous le texte original. Les terminaisons `?`, `!`, `...` et `…` sont également reconnues.
4. Pendant la requête, continuer à saisir ` Je suis étudiant`. L'éditeur reste interactif.
5. Ajouter `.` : seule cette nouvelle phrase doit être ajoutée à la file.
6. Remplacer `étudiant` par `développeur` et terminer la phrase. La phrase corrigée est retraduite; la première traduction est conservée.
7. Supprimer la deuxième phrase : sa traduction disparaît.
8. Changer la langue cible vers Anglais : les traductions sont recalculées avec cette paire.
9. Cliquer sur **Traduire** avec un texte sans ponctuation pour montrer le mode manuel.
10. Fermer puis relancer l'application pour montrer que les fichiers d'historique persistent. L'interface ne possède pas encore de navigateur d'historique.
11. Montrer `make test`, puis `docs/ARCHITECTURE.md` pour expliquer le parseur, la file, `GTask`, le client HTTP et le service local.

Les traductions peuvent varier. Le parseur utilise des heuristiques simples pour les abréviations, les nombres, URL et adresses e-mail; il ne remplace pas une analyse linguistique complète.
