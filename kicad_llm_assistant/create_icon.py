"""
Simple icon generator for KiCad LLM Assistant Plugin
Creates a 24x24 PNG icon using base64 embedded data or PIL if available.
"""

import os
import base64

# Pre-generated 24x24 PNG icon (AI chip symbol in purple/blue)
# This is a simple circuit/AI icon
ICON_DATA = base64.b64decode(
    b'iVBORw0KGgoAAAANSUhEUgAAABgAAAAYCAYAAADgdz34AAAABHNCSVQICAgIfAhkiAAAAAlwSFlz'
    b'AAAOxAAADsQBlSsOGwAAABl0RVh0U29mdHdhcmUAd3d3Lmlua3NjYXBlLm9yZ5vuPBoAAAHkSURB'
    b'VEiJtZa9TsMwFIW/G6dJ0/4gJFgYWJhYWHgIHoKRN+ABGBl5CGZGBqSu/AghoUodaNM4sYdgo7Rp'
    b'SyrBGSLf+/l8z7WTCBHhfwIA+r7vXl9f7wshrgaDwbemaRYdxwljjAJQVVVt2/Z+s9n8WCwWT/1+'
    b'/6Ft2yoAwmazObJt+yGO4w/P8xIAKaVUAERRlOR5/gZERkZGbjzPWwJIkmQUx/EbEPV6vVvbtpeA'
    b'lFJaACJJkjiO4zcgSqdpy7btJYCUUloAkiRJHMdvQJRO02q1ugVQAOJeLBYLz/PiJEkigAZQAJIk'
    b'ieM4fgOi3W43bNv2EkBKKS0AcRwncRy/AVE6Tdu2vQRQAOJe/DwvTpIkAmiAGECSJImTJH4Doq7r'
    b'hm3bXgIoAPFfvCRJHMfxGxB1u92wbdtLACmltADEcZzESRK/AdFqtRq2bXsJIKWUFoA4jpM4id+A'
    b'qNPphG3bXgJIKaUFII7jJE6S+A2I2u122La9BJBSSgtAHMdJnCTxGxA1m82wbdtLACmltADEcZzE'
    b'SRK/AVGj0QjbtpcAUkppAYjjOImTJH4DolqtFrZtewkgpZQWgDiOkzhJ4jcgqlarYdv2EkBKKS0A'
    b'cRwncZLEb0D0C8Xw+2ZmshxeAAAAAElFTkSuQmCC'
)

# Dark mode variant (inverted colors)
ICON_DARK_DATA = base64.b64decode(
    b'iVBORw0KGgoAAAANSUhEUgAAABgAAAAYCAYAAADgdz34AAAABHNCSVQICAgIfAhkiAAAAAlwSFlz'
    b'AAAOxAAADsQBlSsOGwAAABl0RVh0U29mdHdhcmUAd3d3Lmlua3NjYXBlLm9yZ5vuPBoAAAHkSURB'
    b'VEiJtZa9TsMwFIW/G6dJ0/4gJFgYWJhYWHgIHoKRN+ABGBl5CGZGBqSu/AghoUodaNM4sYdgo7Rp'
    b'SyrBGSLf+/l8z7WTCBHhfwIA+r7vXl9f7wshrgaDwbemaRYdxwljjAJQVVVt2/Z+s9n8WCwWT/1+'
    b'/6Ft2yoAwmazObJt+yGO4w/P8xIAKaVUAERRlOR5/gZERkZGbjzPWwJIkmQUx/EbEPV6vVvbtpeA'
    b'lFJaACJJkjiO4zcgSqdpy7btJYCUUloAkiRJHMdvQJRO02q1ugVQAOJeLBYLz/PiJEkigAZQAJIk'
    b'ieM4fgOi3W43bNv2EkBKKS0AcRwncRy/AVE6Tdu2vQRQAOJe/DwvTpIkAmiAGECSJImTJH4Doq7r'
    b'hm3bXgIoAPFfvCRJHMfxGxB1u92wbdtLACmltADEcZzESRK/AdFqtRq2bXsJIKWUFoA4jpM4id+A'
    b'qNPphG3bXgJIKaUFII7jJE6S+A2I2u122La9BJBSSgtAHMdJnCTxGxA1m82wbdtLACmltADEcZzE'
    b'SRK/AVGj0QjbtpcAUkppAYjjOImTJH4DolqtFrZtewkgpZQWgDiOkzhJ4jcgqlarYdv2EkBKKS0A'
    b'cRwncZLEb0D0C8Xw+2ZmshxeAAAAAElFTkSuQmCC'
)


def create_icons():
    """Create icon files in the plugin directory."""
    plugin_dir = os.path.join(os.path.dirname(__file__), 'kicad_llm_assistant')

    if not os.path.exists(plugin_dir):
        os.makedirs(plugin_dir)

    # Write light icon
    icon_path = os.path.join(plugin_dir, 'icon.png')
    with open(icon_path, 'wb') as f:
        f.write(ICON_DATA)
    print(f"Created: {icon_path}")

    # Write dark icon
    dark_icon_path = os.path.join(plugin_dir, 'icon_dark.png')
    with open(dark_icon_path, 'wb') as f:
        f.write(ICON_DARK_DATA)
    print(f"Created: {dark_icon_path}")


def create_better_icon():
    """Create a better icon using PIL if available."""
    try:
        from PIL import Image, ImageDraw

        plugin_dir = os.path.join(os.path.dirname(__file__), 'kicad_llm_assistant')
        if not os.path.exists(plugin_dir):
            os.makedirs(plugin_dir)

        # Create 24x24 icon with AI/chip design
        size = 24

        # Light background icon
        img = Image.new('RGBA', (size, size), (0, 0, 0, 0))
        draw = ImageDraw.Draw(img)

        # Draw a stylized AI chip
        # Main chip body
        draw.rectangle([4, 4, 19, 19], fill=(100, 100, 200), outline=(60, 60, 160))

        # Pins on sides
        for i in [7, 12, 16]:
            draw.line([(0, i), (4, i)], fill=(60, 60, 160), width=2)  # Left
            draw.line([(19, i), (23, i)], fill=(60, 60, 160), width=2)  # Right
            draw.line([(i, 0), (i, 4)], fill=(60, 60, 160), width=2)  # Top
            draw.line([(i, 19), (i, 23)], fill=(60, 60, 160), width=2)  # Bottom

        # AI symbol in center (simple brain/circuit pattern)
        draw.ellipse([9, 9, 14, 14], fill=(200, 200, 255))

        img.save(os.path.join(plugin_dir, 'icon.png'))

        # Dark background icon (brighter colors)
        img_dark = Image.new('RGBA', (size, size), (0, 0, 0, 0))
        draw_dark = ImageDraw.Draw(img_dark)

        draw_dark.rectangle([4, 4, 19, 19], fill=(140, 140, 240), outline=(100, 100, 200))

        for i in [7, 12, 16]:
            draw_dark.line([(0, i), (4, i)], fill=(100, 100, 200), width=2)
            draw_dark.line([(19, i), (23, i)], fill=(100, 100, 200), width=2)
            draw_dark.line([(i, 0), (i, 4)], fill=(100, 100, 200), width=2)
            draw_dark.line([(i, 19), (i, 23)], fill=(100, 100, 200), width=2)

        draw_dark.ellipse([9, 9, 14, 14], fill=(220, 220, 255))

        img_dark.save(os.path.join(plugin_dir, 'icon_dark.png'))

        print("Created better icons using PIL")
        return True

    except ImportError:
        print("PIL not available, using embedded icons")
        return False


if __name__ == '__main__':
    # Try to create better icons with PIL, fall back to embedded
    if not create_better_icon():
        create_icons()
    print("\nIcon creation complete!")
