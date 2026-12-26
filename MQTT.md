# MQTT sur Boiler

Version locale pour la Tenstar. Le service est désactivé par défaut et fonctionne uniquement en publication. Il ne comporte aucun sujet de pilotage du chauffe-eau.

## Configuration

1. Dans **Settings → MQTT** (ou **Réglages → MQTT**), avec accès complet, activer MQTT. Le portail Wi-Fi initial ne donne aucun accès à cette configuration.
2. Indiquer le nom DNS ou l’IPv4 du courtier, sans protocole, chemin ni identifiants. Le port initial est 1883, ou 8883 quand TLS est sélectionné. Les ports personnalisés sont acceptés.
3. Choisir le préfixe, par exemple `/sensors/boiler`. Un champ vide restaure `boiler/boiler-<12 chiffres hexadécimaux>`, propre à la carte. Un slash initial est préservé. Sont refusés les espaces, le slash final, les jokers, les guillemets doubles, les barres obliques inverses et les caractères hors ASCII imprimable. Limite de 96 octets.
4. Renseigner si nécessaire le nom d’utilisateur (64 octets) et le mot de passe (128 octets). Si les champs restent vides, les secrets antérieurs sont conservés. Pour les supprimer, cocher la case d’effacement. Après changement d’hôte, de port ou de TLS, saisir à nouveau les identifiants enregistrés ou les effacer.
5. Avec TLS, sélectionner un serveur de temps joignable (par défaut `pool.ntp.org`). Le client attend une heure valide et vérifie le nom du serveur et son certificat avec les autorités intégrées à ESP-IDF ou un certificat d’autorité privé fourni au format PEM (3 072 octets au maximum). Une case permet de revenir aux autorités intégrées. Ne pas saisir de clé privée.
6. Choisir les sorties et cliquer sur **Save MQTT**. Les paramètres sont enregistrés en NVS et appliqués par la tâche MQTT. Les réglages généraux de l’interface ont leur propre bouton. La connexion continue avec l’accès web limité ou fermé.

Le portail de réglage utilise HTTP en clair, sans mot de passe applicatif. Le réserver à un réseau de confiance. TLS protège la liaison MQTT uniquement. La configuration locale n’est pas chiffrée par ce firmware. Les réponses GET n’incluent ni le nom d’utilisateur, ni le mot de passe, ni le contenu du certificat. Le statut, la dernière erreur, les messages acceptés par le client depuis le démarrage et les pertes de file sont consultables avec accès complet. Un compteur de messages acceptés ne garantit pas la livraison.

## Sujets

Chaque suffixe est ajouté au préfixe avec un slash. Par exemple, `/sensors/boiler/water` donne la température T03 en degrés Celsius.

| Sortie | Défaut si MQTT activé | Suffixes |
| --- | --- | --- |
| Disponibilité | Toujours | `availability` avec `online` ou `offline`, conservé par le courtier, testament MQTT |
| État JSON | Oui | `state` avec les cinq températures, la commande, les équipements et la fraîcheur |
| Synthèse | Oui | `mode` (Auto, Eco, Boost), `target` (°C), `water` (°C), `equipment` (masque décimal) |
| Trames FL | Oui | `raw` en hexadécimal, uniquement à la réception d’une commande ou réponse reconnue |
| Valeurs individuelles | Non | `t01` à `t05` en °C, `compressor`, `fan`, `electric`, `external` en ON ou OFF |
| Découverte Home Assistant | Non | 7 capteurs et 4 capteurs binaires via `homeassistant/{sensor ou binary_sensor}/{identifiant}/{clé}/config`, conservés, nécessite JSON |

Les mesures sont envoyées en QoS 0 sans rétention uniquement à la réception d’une trame reconnue. Une reconnexion annonce la disponibilité et la découverte configurée, sans republier les mesures en cache. Les entités Home Assistant expirent après 720 secondes sans nouvelle publication. Les âges décrivent l’instant de publication et ne sont pas actualisés en l’absence de trame. Les sorties texte omettent les valeurs manquantes ou vieilles de plus de 720 secondes. Le JSON conserve les dernières données connues. `values` suit l’ordre T01 à T05, `age` et `command.age` sont en secondes. `stale` et `command_stale` sont indépendants, car la réponse immédiate peut encore décrire l’état précédent. Le bit de grande vitesse reste une hypothèse, sans entité dédiée.

Les entités de découverte et la disponibilité sont publiées à la connexion. Désactiver la découverte ne supprime pas les annonces précédentes du courtier. Le client ne rejoue pas d’archive après une coupure. Une file de huit trames isole l’acquisition radio du réseau. Le compteur de pertes concerne uniquement cette file.

## Vérification locale sans déploiement

```sh
python3 tests/test_mqtt.py
node tests/web.cjs
pio run -e tenstar
```

Ces tests couvrent les formats, les combinaisons de sorties, les réglages simulés et la compilation. La persistance sur carte, la liaison à un courtier, TLS et l’import réel dans Home Assistant restent à vérifier.
