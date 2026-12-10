<?xml version="1.0" encoding="UTF-8"?>
<!-- Données de test : un bâtiment LOD1 (gml:Solid, coordonnées en gml:pos, sans
     srsDimension) et une route plane : le chargeur ne se limite pas aux bâtiments. -->
<CityModel xmlns="http://www.opengis.net/citygml/2.0"
  xmlns:bldg="http://www.opengis.net/citygml/building/2.0"
  xmlns:tran="http://www.opengis.net/citygml/transportation/2.0"
  xmlns:gml="http://www.opengis.net/gml">
 <cityObjectMember>
  <bldg:Building gml:id="BOITE">
   <bldg:lod1Solid><gml:Solid srsName="EPSG:2154"><gml:exterior><gml:CompositeSurface>
    <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:pos>0 0 0</gml:pos><gml:pos>0 10 0</gml:pos><gml:pos>10 10 0</gml:pos><gml:pos>10 0 0</gml:pos><gml:pos>0 0 0</gml:pos></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
    <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:pos>0 0 5</gml:pos><gml:pos>10 0 5</gml:pos><gml:pos>10 10 5</gml:pos><gml:pos>0 10 5</gml:pos><gml:pos>0 0 5</gml:pos></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
    <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:pos>0 0 0</gml:pos><gml:pos>10 0 0</gml:pos><gml:pos>10 0 5</gml:pos><gml:pos>0 0 5</gml:pos><gml:pos>0 0 0</gml:pos></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
    <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:pos>10 0 0</gml:pos><gml:pos>10 10 0</gml:pos><gml:pos>10 10 5</gml:pos><gml:pos>10 0 5</gml:pos><gml:pos>10 0 0</gml:pos></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
    <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:pos>10 10 0</gml:pos><gml:pos>0 10 0</gml:pos><gml:pos>0 10 5</gml:pos><gml:pos>10 10 5</gml:pos><gml:pos>10 10 0</gml:pos></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
    <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:pos>0 10 0</gml:pos><gml:pos>0 0 0</gml:pos><gml:pos>0 0 5</gml:pos><gml:pos>0 10 5</gml:pos><gml:pos>0 10 0</gml:pos></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
   </gml:CompositeSurface></gml:exterior></gml:Solid></bldg:lod1Solid>
  </bldg:Building>
 </cityObjectMember>
 <cityObjectMember>
  <tran:Road gml:id="ROUTE">
   <tran:lod1MultiSurface><gml:MultiSurface srsDimension="3">
    <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing><gml:posList>20 0 0 30 0 0 30 4 0 20 4 0 20 0 0</gml:posList></gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
   </gml:MultiSurface></tran:lod1MultiSurface>
  </tran:Road>
 </cityObjectMember>
</CityModel>
