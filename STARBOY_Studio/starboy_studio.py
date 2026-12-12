#!/usr/bin/env python3
"""STARBOY Studio launcher: image-to-geometry pose converter."""
from pathlib import Path
import runpy, sys
converter_dir = Path(__file__).parent / "pixel_converter"
sys.path.insert(0, str(converter_dir))
runpy.run_path(str(converter_dir / "geometry_studio.py"), run_name="__main__")
