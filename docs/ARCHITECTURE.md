# Documentation du code de WsusOffline

Le projet a deux parties : des scripts Python qui préparent la liste des mises à jour, et un programme C qui les télécharge et les installe. La liste est intégrée à l'exécutable à la compilation.

```
Catalogue Microsoft Update
   │  cat.py
   ├── build7.py  → win7.csv ┐
   └── buildxp.py → xp.csv   ┴→ manifest.csv → gen_manifest.py → manifest.h → wsusoff.exe
```

## Fichiers

| Fichier | Rôle |
|---|---|
| `cat.py` | Recherche dans le catalogue Microsoft et récupère les adresses et empreintes |
| `build7.py` | Produit la liste Windows 7, à partir de 11 mises à jour choisies |
| `buildxp.py` | Produit la liste Windows XP, à partir de `data/xp_detail.json` |
| `manifest.csv` | Liste complète : `win7.csv` suivi de `xp.csv` |
| `src/gen_manifest.py` | Convertit `manifest.csv` en chaîne C |
| `src/core.c`, `core.h` | Règles sans appel Windows, donc testables partout |
| `src/main.c` | Menu, téléchargement, vérification, installation, redémarrage |
| `src/test_core.c` | Tests de `core.c` |

## Format du manifeste

Une ligne par fichier, 7 champs séparés par `;`. Les lignes qui commencent par `#` sont ignorées.

```
os;arch;ordre;kb;url;sha1;description
```

- `os` vaut `XP` ou `7`, et `arch` vaut `x86` ou `x64`.
- `ordre` fixe l'ordre d'installation, en commençant par les Service Packs.
- `sha1` contient 40 caractères hexadécimaux. Une ligne invalide est ignorée.

La version 1.0.0 contient 189 entrées : 167 pour XP, 11 pour Windows 7 32 bits et 11 pour Windows 7 64 bits. Le programme en accepte 512 au maximum (`items` dans `main.c`).

## Téléchargement

1. Un fichier déjà présent avec la bonne empreinte n'est pas repris.
2. Le téléchargement se fait dans un fichier `.part`, renommé seulement si l'empreinte SHA-1 est correcte.
3. Si HTTPS échoue, l'outil réessaie en HTTP, car Windows XP ne gère pas le HTTPS moderne. La vérification de l'empreinte protège alors le contenu.

## Installation

1. L'outil contrôle la version de Windows, la langue pour XP et les droits administrateur.
2. Il vérifie tous les fichiers nécessaires **avant** de commencer. S'il en manque un, rien n'est installé.
3. Chaque fichier est revérifié et verrouillé juste avant son lancement, pour qu'il ne puisse pas être remplacé entre-temps.
4. Les `.msu` passent par `wusa.exe`, et les autres fichiers sont lancés directement en mode silencieux.
5. Si une mise à jour l'exige, l'outil s'inscrit dans la clé de registre `RunOnce`, puis propose de redémarrer.

| Code de l'installeur | Résultat |
|---|---|
| `0` | Installée |
| `3010`, `1641` | Installée, redémarrage requis |
| `0x240006`, `0x80240017` | Déjà présente ou non applicable |
| Autre | Échec, noté dans le journal ; l'installation continue |

`needs_reboot_now` liste les mises à jour après lesquelles il faut redémarrer avant de continuer : Service Packs, certaines piles de maintenance, prise en charge de SHA-2, cumul de 2016 et .NET 4.8.

### Suivi par poste

- `journal\<poste>.log` : messages horodatés.
- `journal\<poste>.ok` : fichiers traités, non relancés ensuite. Supprimez-le pour tout rejouer.

## Compiler

Il faut `gcc`, `python3` et `i686-w64-mingw32-gcc`, par exemple sous Linux ou WSL.

```sh
cp manifest.csv src/
sh src/build.sh
```

Le script lance les tests, puis crée `src/wsusoff.exe`. La copie est nécessaire, car `build.sh` cherche `manifest.csv` dans `src/`.

## Mettre à jour la liste

Depuis la racine du projet, avec un accès à Internet :

```sh
python3 build7.py > win7.csv
(cd data && PYTHONPATH=.. python3 ../buildxp.py) > xp.csv
cat win7.csv xp.csv > manifest.csv
```

`buildxp.py` lit `xp_detail.json` dans le dossier courant, d'où le passage par `data`. Le script qui a produit ce fichier n'est pas dans le dépôt.

Relisez les différences avant de compiler : les empreintes du manifeste décident de ce que l'outil acceptera d'exécuter.

## Limites connues

- SHA-1 est l'empreinte fournie par le catalogue. Elle détecte une altération, mais elle est moins robuste que SHA-256.
- Si la clé change de lettre après un redémarrage, la reprise automatique échoue : relancez l'outil à la main.
- Les tests couvrent `core.c`, pas le téléchargement ni l'installation réelle.
