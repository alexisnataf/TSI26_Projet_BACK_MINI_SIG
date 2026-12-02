#include "geoback/version.hpp"
#include <iostream>

int main() {
    std::cout << geoback::gdalVersion() << '\n';
    
}