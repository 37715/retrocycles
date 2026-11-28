"""Generate the bundled static Medium face. Requires fonttools==4.60.1.

The game loads this prebuilt file directly; players need no Python packages.
The variable source and both font files remain under the included SIL OFL.
"""
from pathlib import Path
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

folder = Path(__file__).resolve().parents[1] / 'assets/fonts'
font = TTFont(folder / 'Manrope.ttf')
instantiateVariableFont(font, {'wght': 500}, inplace=True)
font.save(folder / 'Manrope-Text.ttf')
print('Generated Manrope-Text.ttf at weight 500')
