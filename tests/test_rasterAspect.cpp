// tests/test_aspect.cpp
#include "geoback/rasterAspect.h"
#include "geoback/source_descriptor.h"
#include "geoback/error.h"

#include <iostream>
#include <cassert>
#include <filesystem>

namespace fs = std::filesystem;

std::string dir = std::filesystem::path(__FILE__).parent_path();

int main() {
    const std::string in  = dir + "/geoTiff/flood.tif";
    const std::string out = dir + "/geoTiff/aspect_out.tif";

    // Nettoyer une éventuelle sortie antérieure
    std::error_code ec;
    fs::remove(out, ec);

    // --- Test 1 : cas nominal ---
    {
        geoback::RasterAspect aspect;
        geoback::SourceDescriptor desc;
        desc.location = in;
        aspect.compute(desc, out);

        assert(fs::exists(out));
        std::cout << "[PASS] cas nominal\n";
    }

    // --- Test 2 : extension invalide ---
    {
        geoback::RasterAspect aspect;
        geoback::SourceDescriptor desc;
        desc.location = in;
        bool thrown = false;
        try {
            aspect.compute(desc, dir + "/geoTiff/aspect_out2.shp");
        } catch (const geoback::Error& e) {
            thrown = true;
            std::cout << "[PASS] extension invalide : " << e.what() << "\n";
        }
        assert(thrown);
    }

    // --- Test 3 : fichier d'entrée inexistant ---
    {
        geoback::RasterAspect aspect;
        geoback::SourceDescriptor desc;
        desc.location = dir + "/geoTiff/nonexistent.tif";
    
        bool thrown = false;
        try {
            aspect.compute(desc, dir + "/geoTiff/aspect_out3.tif");
        } catch (const geoback::Error& e) {
            thrown = true;
            std::cout << "[PASS] entrée inexistante : " << e.what() << "\n";
        }
        assert(thrown);
    }

    // Cleanup
    fs::remove(out, ec);

    std::cout << "\nTous les tests sont passés. whouhou\n";
    return 0;
}   