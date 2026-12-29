# Capybara facial controls

The same [cage and pose names](../../../data/art/head.json) drive both bodies. A character called `Commando.Quad` has a mesh called `Commando.Quad.Face`. Blender shape values run from zero at rest to one at the strongest expression. Start from the neutral mesh in a close-up and work at roughly half strength. Both eyes should still look sleepy.

| Intention | Pose |
| --- | --- |
| Smile | Use the two mouthSmile keys. The rear corners of the muzzle draw back and lift the cheek pads. |
| Frown | Pair mouthFrown with browDown on the same side. The brow lowers, the lower lip falls and the ear folds. Use the ear bone to swivel it. |
| Surprise | Pair eyeWide with noseSneer. The lids part and nostrils flare. Reserve the full wide-eyed expression for the [boss gulp](../../../docs/canon.md#1-commandos-vitamin-c-habit). |
| Blink | eyeBlink brings both soft rims together and recesses the cornea. Side keys let a single eye inspect the bottle. |
| Speech | Each of the 15 viseme keys sets jaw travel, lip rounding, contact and tongue extension. The vowels part the heavy lower jaw. Keep the key sum near one when crossfading. |
| Puffs | cheekPuff is a small breath. cheeks_full stretches both whisker pads and rounds the lower cheeks. |
| Swallow | Pulse gulp_01 through gulp_04 in order, overlapping adjacent keys. Ease cheeks_full out as the lump reaches the loose skin below the jaw. |

The jaw bone rotates the lower mouth from the back. The jawOpen key stretches it towards the chin. Reduce one as the other increases. The head bone rotates the complete helmet in flight. In the bath the balance bone provides the socket for the orange. All position measurements are in Blender metres, with the snout pointing along +Y.

Every guard hair has a bind point on the source mesh. The Follow the skin modifier samples the posed vertex before moving the strand. Keep the source meshes and their topology when appending a collection. The flight export uses triangular tips on small four-corner cards planted from the same field.
