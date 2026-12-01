# Les Règles pour tous 
## Ubuntu : 

**sudo apt update && sudo apt install build-essential cmake libgdal-dev**

## Build and Run

**git clone https://github.com/alexisnataf/TSI26_Projet_BACK_MINI_SIG.git <br>
cd TSI26_Projet_BACK_MINI_SIG <br>
cmake -S . -B build <br>
cmake --build build <br>**

Vous devez avoir :

"Built target geoback" et avoir un fichier build/libgeoback.a

## Indispensables 

1. Pour chaque fonctionnalité veuillez créer une branche spécifique en suivant cette ordre : <br>
   **git checkout main <br>
   git pull <br>
   git checkout -b <USnumero_nom_de_la_branche>** <br> 
3. Ne poussez jamais vers le main avant qu'un/une devops ne le valide.
4. Après la validation d'une fonctionnalité et sa fusion dans le main, le/la devops devra mettre à jour le tag
   Exemple : **git tag v0.2 && git push origin v0.2**
5. Si **include/geoback** a changé, prévenir l'équipe Front
