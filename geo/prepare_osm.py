"""Retain geometry and modelling tags, omitting contributor and contact metadata."""

import argparse
from pathlib import Path

import osmium

FIELDS = {
    "type",
    "area",
    "access",
    "aeroway",
    "amenity",
    "area:highway",
    "barrier",
    "bridge",
    "building",
    "building:levels",
    "building:part",
    "height",
    "highway",
    "indoor",
    "landuse",
    "lanes",
    "leisure",
    "level",
    "location",
    "man_made",
    "min_height",
    "name",
    "natural",
    "oneway",
    "parking",
    "place",
    "railway",
    "roof:shape",
    "service",
    "surface",
    "tourism",
    "tunnel",
    "water",
    "waterway",
    "width",
}


def prepare(source, output):
    header = osmium.io.Reader(source).header()
    fmt = osmium.io.File(str(output), "pbf,add_metadata=false")
    with osmium.SimpleWriter(fmt, header=header) as writer:
        for feature in osmium.FileProcessor(source):
            tags = {item.k: item.v for item in feature.tags if item.k in FIELDS}
            writer.add(feature.replace(tags=tags) if len(tags) != len(feature.tags) else feature)
    for feature in osmium.FileProcessor(output):
        if feature.uid or feature.user or any(t.k not in FIELDS for t in feature.tags):
            raise ValueError("Metadata found in published extract")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    prepare(args.input, args.output)
