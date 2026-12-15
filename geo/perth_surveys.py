"""Cache City of Perth ArcGIS features intersecting the driving map."""

import json

import requests


def fetch_survey(service, path):
    params = {
        "geometry": "115.8296,-31.97984,115.8804,-31.93655",
        "geometryType": "esriGeometryEnvelope",
        "inSR": 4326,
        "spatialRel": "esriSpatialRelIntersects",
        "outSR": 4326,
        "where": "1=1",
        "outFields": "*",
        "returnGeometry": "true",
        "orderByFields": "OBJECTID",
        "resultRecordCount": 2000,
        "f": "geojson",
    }
    features = []
    while True:
        page = requests.get(service, params=dict(params, resultOffset=len(features)), timeout=70)
        page.raise_for_status()
        data = page.json()
        rows = data["features"]
        features.extend(rows)
        if not data.get("properties", {}).get("exceededTransferLimit", len(rows) == 2000):
            break
        if not rows:
            raise ValueError("Empty page while reading survey records")
    if not features or len({f["properties"]["OBJECTID"] for f in features}) != len(features):
        raise ValueError("Empty or duplicate survey records")
    path.parent.mkdir(exist_ok=True, parents=True)
    path.write_text(
        json.dumps({"type": "FeatureCollection", "features": features}, separators=(",", ":"))
    )
