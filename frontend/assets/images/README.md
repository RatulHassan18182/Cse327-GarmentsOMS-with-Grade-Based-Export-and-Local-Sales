# Landing page images

The landing page (`frontend/landing/index.html`) uses these files.
To swap a photo, replace the file but keep the exact same name.
If a file is missing, its slot falls back to a garment line drawing.

| File name                  | Where it shows            | Shape / ratio      | Suggested subject                                   |
| -------------------------- | ------------------------- | ------------------ | --------------------------------------------------- |
| `hero-model.png`           | Hero (cut-out on arch)    | ~1:1, transparent  | Person cut out from the background (PNG)            |
| `collection-shirts.jpg`    | Collections, large tile   | 4:5 portrait       | Men's shirts (on a model or a rail)                 |
| `collection-tshirts.jpg`   | Collections               | 1:1 or 4:3         | T-shirts                                            |
| `collection-trousers.jpg`  | Collections               | 1:1 or 4:3         | Trousers                                            |
| `collection-jackets.jpg`   | Collections               | 1:1 or 4:3         | Jackets                                             |
| `collection-casual.jpg`    | Collections               | 1:1 or 4:3         | Casual wear (hoodies, polos, etc.)                  |
| `about-atelier.jpg`        | About, large arch         | 4:5 portrait       | Garment workshop, tailoring, fabric rolls           |
| `about-fabric.jpg`         | About, small circle       | 1:1 square         | Close-up of fabric or folded garments               |
| `cta-model.jpg`            | Contact panel (arch)      | 4:5 portrait       | Male model, minimalist outfit                       |
| `studio-*.jpg`             | Design Studio garment cards | 1:1 square       | Model wearing the garment, in a colour that stands out from the background |

## Tips

- **Look:** keep backgrounds soft and neutral (cream, beige, light gray, sage) so they match the page.
- **Size:** about 1200 px on the long side is enough. Compress each image to under 300 KB
  (for example with squoosh.app). Keep the `.jpg` name even after compressing.
- **Licence:** use photos you are allowed to use. If you plan to sell this front end as a
  template, check that the licence allows redistribution, or ship it without the photos.

## Prompt for an AI image generator (for the 3D model look)

> Photorealistic 3D render of a male fashion model, full body, standing in a relaxed pose,
> wearing [OUTFIT], soft warm studio lighting, plain warm off-white background (#F8F7F2),
> muted sage and beige tones, editorial menswear campaign style, high detail fabric texture,
> portrait orientation 4:5.

Replace `[OUTFIT]` with, for example:
- an oversized linen shirt and relaxed beige trousers (hero)

## Current photos (all from Pexels, free under the Pexels License: https://www.pexels.com/license/)

| File                      | Source                                   |
| ------------------------- | ---------------------------------------- |
| `hero-model.png`          | Your own photo (IMG_2958), background removed and enhanced |
| `collection-shirts.jpg`   | https://www.pexels.com/photo/15122343/    |
| `collection-tshirts.jpg`  | https://www.pexels.com/photo/27603739/    |
| `collection-trousers.jpg` | https://www.pexels.com/photo/8525633/    |
| `collection-jackets.jpg`  | https://www.pexels.com/photo/1040880/   |
| `collection-casual.jpg`   | https://www.pexels.com/photo/17630522/   |
| `about-atelier.jpg`       | https://www.pexels.com/photo/4492087/    |
| `about-fabric.jpg`        | https://www.pexels.com/photo/4109797/    |
| `cta-model.jpg`           | https://www.pexels.com/photo/20609525/   |
| `studio-tshirt.jpg`       | https://www.pexels.com/photo/10520503/    |
| `studio-polo.jpg`         | https://www.pexels.com/photo/29381847/   |
| `studio-shirt.jpg`        | https://www.pexels.com/photo/19119914/    |
| `studio-hoodie.jpg`       | https://www.pexels.com/photo/12504303/    |
| `studio-sweatshirt.jpg`   | https://www.pexels.com/photo/11135788/   |
| `studio-jacket.jpg`       | https://www.pexels.com/photo/18838719/    |
| `studio-pant.jpg`         | https://www.pexels.com/photo/12056637/   |
| `studio-shorts.jpg`       | https://www.pexels.com/photo/27442883/   |

The Pexels License allows free use, including commercial use, without attribution. It does not
allow selling the photos unaltered on their own, so if you sell this front end as a template,
leave the photos out of the package (buyers add their own).
