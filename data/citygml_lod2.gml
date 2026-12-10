<?xml version="1.0" encoding="UTF-8"?>
<!-- Données de test : 2 bâtiments LOD2 fictifs en Lambert-93 (+ NGF-IGN69).
     B1 : surfaces dans boundedBy, lod2Solid en xlink, LOD1 en trop (doit être ignoré).
     B2 : géométrie dans un BuildingPart, toit incliné, mur avec une fenêtre (trou). -->
<core:CityModel xmlns:core="http://www.opengis.net/citygml/2.0"
  xmlns:bldg="http://www.opengis.net/citygml/building/2.0"
  xmlns:gen="http://www.opengis.net/citygml/generics/2.0"
  xmlns:gml="http://www.opengis.net/gml" xmlns:xlink="http://www.w3.org/1999/xlink">
 <gml:boundedBy>
  <gml:Envelope srsName="urn:ogc:def:crs,crs:EPSG::2154,crs:EPSG::5698" srsDimension="3">
   <gml:lowerCorner>652100 6862000 0</gml:lowerCorner>
   <gml:upperCorner>652210 6862010 15</gml:upperCorner>
  </gml:Envelope>
 </gml:boundedBy>
 <core:cityObjectMember>
  <bldg:Building gml:id="B1">
   <gml:name>Mairie</gml:name>
   <gen:stringAttribute name="usage"><gen:value>public</gen:value></gen:stringAttribute>
   <bldg:measuredHeight uom="m">12</bldg:measuredHeight>
   <bldg:lod1Solid><gml:Solid><gml:exterior><gml:CompositeSurface srsDimension="3">
    <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:posList>652100 6862000 12 652110 6862000 12 652110 6862010 12 652100 6862010 12 652100 6862000 12</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
    <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:posList>652100 6862000 0 652100 6862010 0 652110 6862010 0 652110 6862000 0 652100 6862000 0</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
   </gml:CompositeSurface></gml:exterior></gml:Solid></bldg:lod1Solid>
   <bldg:lod2Solid><gml:Solid><gml:exterior><gml:CompositeSurface>
    <gml:surfaceMember xlink:href="#B1_toit"/>
    <gml:surfaceMember xlink:href="#B1_mur_sud"/>
    <gml:surfaceMember xlink:href="#B1_mur_est"/>
    <gml:surfaceMember xlink:href="#B1_sol"/>
   </gml:CompositeSurface></gml:exterior></gml:Solid></bldg:lod2Solid>
   <bldg:boundedBy><bldg:RoofSurface gml:id="B1_R"><bldg:lod2MultiSurface><gml:MultiSurface srsDimension="3">
    <gml:surfaceMember><gml:Polygon gml:id="B1_toit"><gml:exterior><gml:LinearRing><gml:posList>652100 6862000 12 652110 6862000 12 652110 6862010 12 652100 6862010 12 652100 6862000 12</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
   </gml:MultiSurface></bldg:lod2MultiSurface></bldg:RoofSurface></bldg:boundedBy>
   <bldg:boundedBy><bldg:WallSurface gml:id="B1_W"><bldg:lod2MultiSurface><gml:MultiSurface srsDimension="3">
    <gml:surfaceMember><gml:Polygon gml:id="B1_mur_sud"><gml:exterior><gml:LinearRing><gml:posList>652100 6862000 0 652110 6862000 0 652110 6862000 12 652100 6862000 12 652100 6862000 0</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
    <gml:surfaceMember><gml:Polygon gml:id="B1_mur_est"><gml:exterior><gml:LinearRing><gml:posList>652110 6862000 0 652110 6862010 0 652110 6862010 12 652110 6862000 12 652110 6862000 0</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
   </gml:MultiSurface></bldg:lod2MultiSurface></bldg:WallSurface></bldg:boundedBy>
   <bldg:boundedBy><bldg:GroundSurface gml:id="B1_G"><bldg:lod2MultiSurface><gml:MultiSurface srsDimension="3">
    <gml:surfaceMember><gml:Polygon gml:id="B1_sol"><gml:exterior><gml:LinearRing><gml:posList>652100 6862000 0 652100 6862010 0 652110 6862010 0 652110 6862000 0 652100 6862000 0</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
   </gml:MultiSurface></bldg:lod2MultiSurface></bldg:GroundSurface></bldg:boundedBy>
  </bldg:Building>
 </core:cityObjectMember>
 <core:cityObjectMember>
  <bldg:Building gml:id="B2">
   <bldg:measuredHeight uom="m">15</bldg:measuredHeight>
   <bldg:consistsOfBuildingPart><bldg:BuildingPart gml:id="B2_P1">
    <bldg:lod2MultiSurface><gml:MultiSurface>
     <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:posList srsDimension="3">652200 6862000 10 652210 6862000 10 652210 6862010 15 652200 6862010 15 652200 6862000 10</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
     <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:posList srsDimension="3">652200 6862000 0 652210 6862000 0 652210 6862000 10 652200 6862000 10 652200 6862000 0</gml:posList></gml:LinearRing></gml:exterior>
      <gml:interior><gml:LinearRing><gml:posList srsDimension="3">652204 6862000 4 652204 6862000 6 652206 6862000 6 652206 6862000 4 652204 6862000 4</gml:posList></gml:LinearRing></gml:interior></gml:Polygon></gml:surfaceMember>
    </gml:MultiSurface></bldg:lod2MultiSurface>
   </bldg:BuildingPart></bldg:consistsOfBuildingPart>
  </bldg:Building>
 </core:cityObjectMember>
</core:CityModel>
