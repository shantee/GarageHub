# GarageHub

Petit projet perso pour éviter de me retrouver encore une fois comme un couillon enfermé dehors.

L’idée est venue après une belle galère : j’avais fermé toutes les portes de la maison, laissé une clé derrière une porte, oublié la télécommande du garage à l’intérieur… et j’ai dû attendre que ma femme rentre pour pouvoir entrer. Bref : très con, très pénible, mais bonne excuse pour bricoler un truc.

J’ai donc regardé le moteur de la porte de garage et découvert qu’on pouvait le piloter directement via le bornier interne, avec une simple impulsion comme un bouton poussoir. Le Wemos D1 commande un relais, le relais simule cet appui, et l’application Android sert de télécommande maison.

## Ce qu’il y a dedans

* une appli Android faite avec Capacitor / HTML / CSS / JS ;
* un programme pour Wemos D1 / ESP8266 ;
* contrôle d’un relais sur D6 ;
* API locale simple : `/open`, `/long`, `/info`, `/ping`, `/scan`, `/wifi`, `/reboot` ;
* OTA activé pour mettre à jour le Wemos en Wi-Fi ;
* réseau Wi-Fi de secours créé par le Wemos si besoin ;
* infos utiles : Wi-Fi, RSSI, uptime, mémoire, heap, etc.

## Matériel

* Wemos D1 / ESP8266
* module relais
* alimentation 5V
* moteur de garage avec entrée bouton poussoir sur bornier

Dans mon cas, le relais est branché côté moteur sur les bornes 5 et 6, comme un simple bouton poussoir.

Côté Wemos :
* Relais IN  -> D6
* Relais VCC -> 5V
* Relais GND -> GND

Le relais utilisé est un modèle “low level trigger”, donc dans le code :
* relais ON = la pin tire vers GND ;
* relais OFF = la pin est relâchée en INPUT.

## Firmware Wemos

Le fichier est ici :
`wemos/garage_wemos/garage_wemos.ino`

Avant upload, remplacer les XXXXXXXX par les vrais SSID / mots de passe Wi-Fi / mot de passe OTA.
Premier upload en USB avec Arduino IDE.
Ensuite, les mises à jour peuvent se faire en OTA directement par Wi-Fi.

## Appli Android

L’appli est dans la partie Capacitor du projet.
Pour compiler :

```bash
./build-apk.sh
