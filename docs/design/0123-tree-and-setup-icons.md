# 0123 - USB Tree and Setup icons

**Status: Agreed.** The maintainers chose the artwork for Windows 0.1.1.0
and later chose blue for the device boxes (roadmap
[question 2040](../roadmap.md)).

Replace the temporary artwork with the xHCI98 3.6.0.0 drawing mirrored
horizontally, with the eject mark on the left. Use cyan (0,255,255) for
the root and solid blue (0,0,255) for the device boxes. Keep the
source's grey connections, black outlines and transparency. Keep the
white corner of the root at 32 and 48 pixels, where it leaves the cyan
fill clear. At 16 pixels use a solid cyan root. Use green for the
usual mark and red for the attention mark.

Generate each icon with 16-, 32- and 48-pixel images in both 16 colours
and 32 bits. The build writes both ICO files to its stage from a
tracked ASCII pixel map derived by the generator from the two owned
xHCI98 inputs. A normal build uses the pixel map and needs no xHCI98
checkout. See [the source identities](../legal-provenance.md) and
[regeneration instructions](../../src/tree/README.md#the-icons).

Keep the Tree's icon IDs and tray state rules, and the Setup starter
and wizard's existing use of the green icon. Compare all twelve
generated images to the source pixel by pixel and inspect previews.
Build the x86 and amd64 Tree and the 98-up Setup starter and wizards.
Run the arrival, text and list checks and the tray and Tree window
host self-tests. See [host verification](../testing/tree-and-setup-icons.md)
for the generated ICO and tray locator checks.
