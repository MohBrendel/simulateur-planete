#!/usr/bin/env python3
"""Le vrai relief du Perdiguere (Pyrenees, 42,694 N 0,502 E), terrain d'essai de la visite.

  python3 nuages/unreal/perdiguere.py --fait dossier      retelecharge les mesures dans dossier et refait perdiguere.npz (besoin de rasterio, scipy et de l'internet)
L'installation se sert de perdiguere.npz, qui est dans le depot : pose() l'ecrit pour le jeu.
Sources : IGN, LiDAR HD, modele numerique de terrain, licence ouverte 2.0 (cote francais) ; Instituto Geografico Nacional, MDT02, CC-BY 4.0, scne.es (cote espagnol) ; au-dela de 3 km, Copernicus DEM GLO-30, (c) DLR e.V. 2010-2014 et (c) Airbus Defence and Space GmbH 2014-2018, fourni sous COPERNICUS par l'Union europeenne et l'ESA."""
import os, sys
ICI = os.path.dirname(os.path.abspath(__file__)); LAT, LON, FIN, N, LOIN, M = 42.694, .502, 2., 3072, 30., 1334      # autour du centre : N points tous les FIN metres, puis M tous les LOIN metres
PAS_Z = .03                # m : un nombre entier de pas par altitude


def telecharge(d):
    from concurrent.futures import ThreadPoolExecutor
    from rasterio.warp import transform
    import subprocess
    (x,), (y,) = transform("EPSG:4326", "EPSG:2154", [LON], [LAT]); x, y = round(x / 2) * 2 - 3400, round(y / 2) * 2 - 3400; quoi = [("loin.tif", "https://copernicus-dem-30m.s3.amazonaws.com/Copernicus_DSM_COG_10_N42_00_E000_00_DEM/Copernicus_DSM_COG_10_N42_00_E000_00_DEM.tif")]
    for a in range(4):
        for b in range(4): quoi.append((f"fr{a}{b}.tif", f"https://data.geopf.fr/wms-r/wms?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap&LAYERS=IGNF_LIDAR-HD_MNT_ELEVATION.ELEVATIONGRIDCOVERAGE.LAMB93&STYLES=&CRS=EPSG:2154&BBOX={x + 1700 * a},{y + 1700 * b},{x + 1700 * (a + 1)},{y + 1700 * (b + 1)}&WIDTH=1700&HEIGHT=1700&FORMAT=image/geotiff"))
    for a in range(3): quoi.append((f"es{a}.tif", f"https://servicios.idee.es/wcs-inspire/mdt?SERVICE=WCS&VERSION=2.0.1&REQUEST=GetCoverage&COVERAGEID=Elevacion4258_2&FORMAT=image/tiff&SUBSET=Lat({LAT - .031:.4f},{LAT + .012:.4f})&SUBSET=Long({LON - .045 + .03 * a:.4f},{LON - .0148 + .03 * a:.4f})"))
    os.makedirs(d, exist_ok=True)
    with ThreadPoolExecutor(6) as e: list(e.map(lambda q: os.path.exists(f"{d}/{q[0]}") or subprocess.run(["curl", "-sf", "--retry", "3", "-m", "120", "-o", f"{d}/{q[0]}", q[1]], check=True), quoi))


def fait(d):
    import glob, numpy as np, rasterio
    from rasterio.transform import from_origin
    from rasterio.warp import Resampling, reproject
    from scipy import ndimage as nd
    telecharge(d); ou = f"+proj=aeqd +lat_0={LAT} +lon_0={LON} +ellps=WGS84 +units=m"      # est et nord, en metres depuis le centre ; premiere ligne au nord
    def lit(motif, n, pas, sorte):
        r = np.full((n, n), np.nan, np.float32)
        for f in sorted(glob.glob(f"{d}/{motif}")):
            with rasterio.open(f) as s:
                a = s.read(1).astype(np.float32); a[(a < 100) | (a > 4000)] = np.nan; b = np.full_like(r, np.nan)
                reproject(a, b, src_transform=s.transform, src_crs="EPSG:2154" if motif[:2] == "fr" else "EPSG:4326", dst_transform=from_origin(-n * pas / 2, n * pas / 2, pas, pas), dst_crs=ou, src_nodata=np.nan, dst_nodata=np.nan, resampling=sorte)
            r = np.where(np.isnan(r), b, r)
        return r
    def coud(a, b, larg):      # la ou a manque, b, remonte ou descendu pour rejoindre a au bord
        manque = np.isnan(a); ecart = nd.median_filter(np.where(manque | np.isnan(b), 0, a - b), 9); dist, (j, i) = nd.distance_transform_edt(manque, return_indices=True); return np.where(manque, b + nd.gaussian_filter(ecart[j, i], 4) * np.exp(-dist * FIN / larg), a)
    h = lit("fr*.tif", N, FIN, Resampling.bilinear); print("LiDAR : %.0f %%" % (100 * np.isfinite(h).mean())); h = coud(h, lit("es*.tif", N, FIN, Resampling.bilinear), 120.); print("avec l'Espagne : %.1f %%" % (100 * np.isfinite(h).mean())); h = coud(h, lit("loin.tif", N, FIN, Resampling.cubic), 200.); loin = lit("loin.tif", M, LOIN, Resampling.average); assert np.isfinite(h).all() and np.isfinite(loin).all()
    # Les lacs : l'IGN y met un plan. Leur fond, que personne n'a mesure ici, descend depuis la rive
    gy, gx = np.gradient(h, FIN); pente = np.hypot(gx, gy); nom, nb = nd.label(nd.binary_opening(nd.maximum_filter(pente, 3) < .012, iterations=2)); eau = np.zeros((N, N), np.uint8); niveaux = []
    for k, ou_ in enumerate(nd.find_objects(nom), 1):
        m = nom[ou_] == k; z = h[ou_][m]
        if m.sum() * FIN**2 < 1200 or np.ptp(z) > .6 or len(niveaux) > 250: continue
        niveaux.append(float(np.median(z))); e = tuple(slice(max(0, s.start - 4), s.stop + 4) for s in ou_); m = nom[e] == k; large = nd.binary_dilation(m, iterations=3) & (abs(h[e] - niveaux[-1]) < .25); m |= large; eau[e][nd.binary_dilation(m, iterations=3) & (h[e] > niveaux[-1] - .3)] = len(niveaux); r = nd.distance_transform_edt(np.pad(m, 1))[1:-1, 1:-1] * FIN; h[e] = np.where(m, niveaux[-1] - .05 - np.minimum(.42 * r, 8 + .25 * r), h[e]); print("lac a %.0f m, %.1f ha" % (niveaux[-1], m.sum() * FIN**2 / 1e4))
    # Un eboulis : 24 a 39 degres, et regulier. Une arete : le sol y tombe des deux cotes
    flou = nd.gaussian_filter(h, 6); gy, gx = np.gradient(flou, FIN); p = np.degrees(np.arctan(np.hypot(gx, gy))); rude = np.sqrt(nd.uniform_filter((h - nd.gaussian_filter(h, 3))**2, 9)); passe = lambda a, b, x: np.clip((x - a) / (b - a), 0, 1); eboulis = passe(22, 27, p) * (1 - passe(37, 41, p)) * (1 - passe(.30, .55, rude)) * (eau == 0); crete = passe(.05, .12, -nd.laplace(nd.gaussian_filter(h.astype(np.float64), 3)) / FIN**2)
    reduit = lambda a: (np.clip(nd.gaussian_filter(a.astype(np.float32), 1.5)[1::4, 1::4], 0, 1) * 255 + .5).astype(np.uint8)
    # La courbe lisse du jeu (B-spline cubique) passera par ces points
    q = lambda a: np.rint((nd.spline_filter(a.astype(np.float64), 3, mode="mirror")) / PAS_Z).astype(np.int32); serre = lambda a: np.diff(np.diff(a, axis=0, prepend=0), axis=1, prepend=0).astype(np.int32)
    import io, lzma; paquet = io.BytesIO(); np.savez(paquet, fin=serre(q(h)), loin=serre(q(loin)), eau=eau, niveaux=np.float32(niveaux), eboulis=reduit(eboulis), crete=reduit(crete)); open(ICI + "/perdiguere.npz.xz", "wb").write(lzma.compress(paquet.getvalue(), preset=6)); print("eboulis : %.0f %% du sol ; fichier de %.1f Mo" % (100 * eboulis.mean(), os.path.getsize(ICI + "/perdiguere.npz.xz") / 1e6)); return h, loin, eau, eboulis, crete


def pose(donnees):
    """Ecrit perdiguere.bin, que Sol.h lit."""
    import io, lzma, numpy as np
    d = np.load(io.BytesIO(lzma.decompress(open(ICI + "/perdiguere.npz.xz", "rb").read()))); z = lambda a: (np.cumsum(np.cumsum(a, axis=1), axis=0) * PAS_Z).astype(np.float32)
    with open(donnees + "/perdiguere.tmp", "wb") as f:
        f.write(b"VRAI"); np.int32([N, M, N // 4, len(d["niveaux"])]).tofile(f); np.float32([LAT, LON, FIN, LOIN]).tofile(f); [x.tofile(f) for x in (z(d["fin"]), z(d["loin"]), d["eau"], d["eboulis"], d["crete"], d["niveaux"])]
    os.replace(donnees + "/perdiguere.tmp", donnees + "/perdiguere.bin")


if __name__ == "__main__":
    if sys.argv[1:2] != ["--fait"]: sys.exit(__doc__)
    fait(sys.argv[2])
