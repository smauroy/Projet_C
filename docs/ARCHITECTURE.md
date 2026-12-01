# Architecture de l'éditeur AutoTranslate

`src/main.c` démarre `GtkApplication`, crée la fenêtre et y place l'éditeur
réutilisable de `src/ui/`.

`editor.c` construit l'écran et écoute le signal `changed` du `GtkTextBuffer`
source. Ce signal est envoyé chaque fois que le texte change. Le programme lit
alors le texte UTF-8 complet, demande au découpeur les phrases terminées, puis
met à jour l'aperçu en lecture seule et le compteur. Il ne touche jamais au
texte source. L'aperçu affiche un message d'attente ; aucun service de
traduction n'est appelé.

`sentence_parser.c` utilise les outils UTF-8 de GLib et ne dépend pas des
widgets GTK. Il reconnaît les points, points d'interrogation et d'exclamation,
ainsi que les groupes comme `?!`, `!!!`, `???`, `...` et `…`. Les guillemets et
parenthèses fermants immédiatement associés restent dans la phrase. Les espaces
de bord sont retirés et une phrase sans lettre ni chiffre est ignorée.

Le point entre deux chiffres est ignoré pour préserver les décimaux. Les
abréviations usuelles (`M.`, `Mme.`, `Mlle.`, `Dr.`, `Pr.`, `Mr.`, `Mrs.`,
`Ms.`) sont reconnues lorsqu'un nom suit. Un point entre une lettre et une
minuscule est tenu pour interne afin de préserver les emails et domaines ; une
majuscule immédiatement après un point reste une frontière, ce qui permet
`Bonjour.Ça va ?`. Ces règles sont volontairement locales : un domaine placé
au milieu d'une phrase et suivi d'une minuscule est ambigu et peut être pris
pour un point interne. La ponctuation sans espace après elle n'est considérée
comme une frontière que si le texte suivant commence par une majuscule.

Une entrée NULL, vide ou UTF-8 invalide donne un tableau vide. `make test`
vérifie ces règles sans ouvrir de fenêtre.
