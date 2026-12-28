# Notes de version

## 1.0.1 (28/12/2026)

- Correction : une mise à jour refusée comme « non applicable » n'est plus notée comme traitée. La version 1.0.0 pouvait annoncer « déjà à jour » alors qu'il en manquait.
- Le suivi des postes repart de zéro : les mises à jour déjà installées peuvent être relancées une fois.
- L'installation s'arrête si un Service Pack échoue.
- Un nom de système inconnu en ligne de commande affiche les valeurs possibles.
- La compilation et `buildxp.py` fonctionnent depuis le dépôt, sans copie manuelle.

## 1.0.0 (19/12/2026)

Première version de WsusOffline, pour mettre à jour des postes Windows XP et Windows 7 sans Internet.

### Fonctions

- Téléchargement depuis les serveurs de Microsoft, avec contrôle de l'empreinte SHA-1.
- 189 fichiers au catalogue : 167 pour Windows XP français 32 bits, 11 pour Windows 7 32 bits et 11 pour Windows 7 64 bits.
- Installation silencieuse dans le bon ordre, avec reprise après redémarrage.
- Journal et suivi séparés pour chaque poste.

### À savoir

- Les mises à jour ne sont pas incluses : prévoyez environ 4 Go pour l'ensemble.
- L'installation demande les droits administrateur. Sauvegardez le poste avant de commencer.
- L'exécutable n'est pas signé : Windows ou un antivirus peut afficher un avertissement.
- Windows XP et Windows 7 ne reçoivent plus de correctifs publics : gardez ces postes de préférence hors d'Internet.
