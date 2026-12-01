# Les Règles pour tous 
## Ubuntu : 
```
sudo apt update && sudo apt install build-essential cmake libgdal-dev
```

## Build and Run

```
git clone https://github.com/alexisnataf/TSI26_Projet_BACK_MINI_SIG.git
cd TSI26_Projet_BACK_MINI_SIG
cmake -S . -B build
cmake --build build
```

Vous devez avoir :

"Built target geoback" et avoir un fichier build/libgeoback.a

## Indispensables 

1. Pour chaque fonctionnalité veuillez créer une branche spécifique en suivant cette ordre :
```
   git checkout main 
   git pull 
   git checkout -b <USnumero_nom_de_la_branche>
   ```
3. Ne poussez jamais vers le main avant qu'un/une devops ne le valide.
4. Après la validation d'une fonctionnalité et sa fusion dans le main, le/la devops devra mettre à jour le tag
   Exemple : **git tag v0.2 && git push origin v0.2**
5. Si **include/geoback** a changé, prévenir l'équipe Front

## Diagramme UML

[![](https://img.plantuml.biz/plantuml/svg/RL3B2i8m4BplL-IeXrpq9Y85Yo9uyE2zX7HR0saMDbjHyEDD7vHItLEOcTsPIHR5iBIDXqiGvCfOLFkFrcgRBv5D3d2arZwmUA8LOeVU9ovHPwG69G40qtDOkf4BiWIlhWxug_JlcX8-cWpeQCWcfYp_c5cKpZoAen2COon6iTO7DJK1kBC9iI9kJAVisK48yxxf_icthobB9_jp703wWcgdQfJ24d6vMaC_6OOo_UiN)](https://editor.plantuml.com/uml/RL3B2i8m4BplL-IeXrpq9Y85Yo9uyE2zX7HR0saMDbjHyEDD7vHItLEOcTsPIHR5iBIDXqiGvCfOLFkFrcgRBv5D3d2arZwmUA8LOeVU9ovHPwG69G40qtDOkf4BiWIlhWxug_JlcX8-cWpeQCWcfYp_c5cKpZoAen2COon6iTO7DJK1kBC9iI9kJAVisK48yxxf_icthobB9_jp703wWcgdQfJ24d6vMaC_6OOo_UiN)

## Rôles de l'équipe

#### Product Owner
- Diego
#### Scrums masters
**Front**: 
- Alexis

**Back**:
- Nolvides

#### Testeurs:
**MOA & MOE**:
- Garance
- Tom

#### DevOps
- Yasmine
- Romain

#### Dev
##### Front
- Oumaima
- Safira
- Emma
- Daouda
- Florian
#### Back
- Ashraf
- Souhaib
- Adnan
- Malek
- Nino
