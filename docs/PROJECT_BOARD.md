# AutoTranslate — état du projet

État vérifié sur la branche `feature/automatic-setup` le 3 décembre 2026.

| Fonctionnalité | État vérifié | Notes |
|---|---|---|
| Application C11 / GTK4 / GLib | Terminée | Interface native et édition conservées. |
| Détection automatique des phrases terminées | Implémentée | Déclenchement après un point, avec coalescence de 120 ms pour les remplacements/pastes. |
| Réutilisation des traductions inchangées | Implémentée | Cache en mémoire par texte de phrase et position dans l’ordre du document. |
| Suppression / réponses périmées | Implémentée | Les traductions supprimées quittent la zone résultat; les tâches devenues obsolètes sont ignorées. |
| Requêtes asynchrones GTask | Implémentée | Une requête automatique active à la fois; callbacks GTK sur le fil principal. |
| Bouton de traduction manuelle | Implémenté | Permet de traduire un document incomplet. |
| Langues fr, en, vi et six directions | Validées par intégration locale | Traductions réelles testées par les scripts LibreTranslate/Argos de ce dépôt. |
| Auto-détection de la langue source | Non implémentée | Les listes source et cible sont sélectionnées manuellement. |
| Ponctuation et abréviations | Partiellement implémentées | Le point termine; les décimales sont protégées. `!`, `?` et les abréviations ne sont pas traités comme frontières. |
| Client HTTP et JSON | Implémenté | Erreurs HTTP, URL, JSON, UTF-8 et transports testés avec serveur local simulé. |
| Persistance de l'historique | Partiellement implémentée | Export binaire + TXT; pas de lecture ni de navigateur dans l'interface; format binaire natif. |
| Installation locale LibreTranslate | Implémentée sur Arch dans l'environnement courant | Scripts Arch/Ubuntu/Debian présents; installation propre Ubuntu/Debian non exécutée ici. |
| Modèles Argos et installation initiale | Vérifiés sur Arch | Une copie isolée sans `.venv`, `.runtime` ni build a créé l'environnement, téléchargé les modèles, lancé GTK et passé les six traductions réelles. Un clone Git d'un commit n'a pas été utilisé. |
| Cycle de vie du service géré | Implémenté | Loopback, port alternatif, logs privés au dépôt, arrêt du seul enfant créé. |
| Build et tests unitaires | Vérifiés | Build, check et 19 tests passent avec sockets locales autorisées. |
| Interface graphique / édition automatique en test | Vérifiée sur l'affichage courant | Test GTK de phrases multiples, texte incomplet et modification d'une phrase exécuté. |
| Validation Arch/Ubuntu/Debian | Partielle | Arch courant vérifié; Ubuntu et Debian restent à tester sur machines correspondantes. |
| Clone Git vierge | Non vérifié | La copie isolée de l'état courant sans caches est validée; les changements actuels ne sont pas encore disponibles dans un commit Git. |

## Prochaines étapes utiles

1. Ajouter des tests d'installation sur Ubuntu et Debian propres.
2. Ajouter un lecteur d'historique et une présentation dans l'interface si le périmètre universitaire le demande.
3. Envisager `!` et `?` comme frontières et ajouter des exceptions d'abréviations avec des tests dédiés.
4. Envisager un bouton d'effacement/export si confirmé par le sujet officiel.
5. Vérifier la démo graphique sur une machine de soutenance avec le cache déjà préparé.
