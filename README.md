# WsusOffline

Outil en un seul fichier qui télécharge les mises à jour de Windows XP (français, 32 bits) et de Windows 7 (32 et 64 bits), puis les installe sur un poste sans Internet.

## Utilisation

1. Copiez `wsusoff.exe` sur une clé USB.
2. Sur un poste connecté, lancez-le et choisissez **1. Télécharger**, puis le système voulu.
3. Sur le poste à mettre à jour, lancez-le depuis la clé en administrateur et choisissez **2. Installer**.
4. Si un Service Pack échoue, l'outil s'arrête : corrigez la cause, puis relancez-le.
5. Acceptez les redémarrages proposés et laissez la clé branchée : l'installation reprend à l'ouverture de session.

Télécharger l'ensemble demande environ 4 Go. Les fichiers sont rangés à côté de l'outil, dans `mises-a-jour\`, et le suivi de chaque poste dans `journal\`.

### En ligne de commande

```
wsusoff telecharger            tout télécharger
wsusoff telecharger 7-x64      XP, 7, 7-x86 ou 7-x64
wsusoff installer              installer sur ce poste
```

## À savoir

- Windows XP et Windows 7 ne reçoivent plus de correctifs publics. Même à jour, ces postes restent vulnérables : gardez-les de préférence hors d'Internet.
- Sauvegardez le poste avant l'installation.
- Un Windows XP dans une autre langue que le français est refusé.

## Documentation

- [Documentation du code](docs/ARCHITECTURE.md)
- [Notes de version](CHANGELOG.md)
