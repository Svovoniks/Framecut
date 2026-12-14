# Framecut logo

**Layers** is the selected [lavender glass concept](logo-options/02-layers.png). The [scalable app icon](org.framecut.Capture.svg) uses native paths and gradients for the panes, highlights and sparkle. [Framecut.png](Framecut.png) is a 1024 × 1024 transparent PNG export. The original concepts were generated with the built-in image_gen tool. [Compare all five](logo-options/Comparison.png) or read their [prompts](logo-options/Prompts.md).

Use the SVG for scalable artwork. The transparent [128-pixel preview](Framecut-128.png) and full-size PNG are direct renders. To regenerate them from the project root with librsvg, run

```sh
rsvg-convert -w 128 -h 128 assets/org.framecut.Capture.svg -o assets/Framecut-128.png
rsvg-convert -w 1024 -h 1024 assets/org.framecut.Capture.svg -o assets/Framecut.png
```

## Previous blue logo

The [blue F](framecut-blue.svg) and [original concept artwork](framecut-concept.png) are preserved for reference. On a managed installation, run `./setup blue-icon` to restore the blue icon and `./setup icon` to return to Layers.

### Previous generation prompt

```text
Use case: logo-brand
Asset type: Framecut desktop app icon and standalone logo, square PNG with true transparent corners.
Design a striking original logo for Framecut, a carefully designed macOS-style screen capture and recording tool for KDE. One icon, straight-on and perfectly upright. A beautifully smooth continuous-corner squircle tile in saturated luminous azure at the upper left shading to rich deep ultramarine blue at the lower right. A subtle bright rim and a very gentle inset highlight give the tile a premium enamel finish.
Hero symbol: A bespoke, chunky white geometric F made from a thick upper-left framing corner with a short horizontal crossbar projecting from its stem. The top bar extends fully to the right, with a precise diagonal cut on its far right tip. A second, separate icy-white thick L-shaped viewfinder corner, rotated to hug the bottom-right, completes the suggestion of a square screen selection around the F. One vivid, perfectly circular vermilion-coral recording dot sits neatly in the blue negative space between the crossbar and the lower-right corner, with visible blue breathing room on every side. The two corner shapes have matching substantial strokes and softened outer elbows. Keep the mark bold, optically balanced and maximally legible when tiny. The F should be unmistakable but graphic rather than typeset.
Composition: square 1:1, tile fills about 93% of canvas, even narrow transparent margin all around. The unified white and coral symbol fills about 70% of the tile. Precise modern vector-like contours, restrained dimensional lighting, no texture, minimal inner shadows for depth. No perspective, no external drop shadow, no detached badges, no camera drawing, no extra strokes, no words or small text. Only this one beautifully finished icon, isolated on true alpha transparency.
```
