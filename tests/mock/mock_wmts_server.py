#!/usr/bin/env python3
"""Faux serveur WMTS local (REST) pour tester sans internet.
   python3 tests/mock/mock_wmts_server.py 8089
   GetCapabilities : http://localhost:8089/WMTSCapabilities.xml
"""
import sys, io, math, zlib, struct
from http.server import BaseHTTPRequestHandler, HTTPServer
PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8089
ORIGIN = 20037508.3427892
RES0 = 2 * ORIGIN / 256
CAPS = f"""<?xml version="1.0" encoding="UTF-8"?>
<Capabilities xmlns="http://www.opengis.net/wmts/1.0" xmlns:ows="http://www.opengis.net/ows/1.1" version="1.0.0">
<Contents>
<Layer><ows:Title>Couche test</ows:Title><ows:Identifier>test</ows:Identifier>
<ows:WGS84BoundingBox><ows:LowerCorner>-180 -85</ows:LowerCorner><ows:UpperCorner>180 85</ows:UpperCorner></ows:WGS84BoundingBox>
<Style isDefault="true"><ows:Identifier>default</ows:Identifier></Style>
<Format>image/png</Format>
<TileMatrixSetLink><TileMatrixSet>PM</TileMatrixSet></TileMatrixSetLink>
<ResourceURL format="image/png" resourceType="tile" template="http://localhost:{PORT}/tile/{{TileMatrix}}/{{TileCol}}/{{TileRow}}.png"/>
</Layer>
<TileMatrixSet><ows:Identifier>PM</ows:Identifier><ows:SupportedCRS>urn:ogc:def:crs:EPSG::3857</ows:SupportedCRS>
""" + "".join(f"""<TileMatrix><ows:Identifier>{z}</ows:Identifier><ScaleDenominator>{RES0/2**z/0.00028:.6f}</ScaleDenominator>
<TopLeftCorner>-20037508.3427892 20037508.3427892</TopLeftCorner><TileWidth>256</TileWidth><TileHeight>256</TileHeight>
<MatrixWidth>{2**z}</MatrixWidth><MatrixHeight>{2**z}</MatrixHeight></TileMatrix>""" for z in range(0, 4)) + """
</TileMatrixSet></Contents></Capabilities>"""

def png(r, g, b):
    raw = b"".join(b"\x00" + bytes([r, g, b]) * 256 for _ in range(256))
    def ch(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    return b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw)) + ch(b"IEND", b"")

class H(BaseHTTPRequestHandler):
    def do_GET(self):
        if "Capabilities" in self.path:
            body, ct = CAPS.encode(), "text/xml"
        elif self.path.startswith("/tile/"):
            z, c, r = self.path[6:-4].split("/")
            body, ct = png((int(c) * 60) % 256, (int(r) * 60) % 256, int(z) * 80), "image/png"
        else:
            self.send_error(404); return
        self.send_response(200); self.send_header("Content-Type", ct)
        self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
    def log_message(self, *a): pass
HTTPServer(("127.0.0.1", PORT), H).serve_forever()
