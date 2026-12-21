# PCB fabrication files

[Download the original Gerber and drill archive](gerbertzip.zip).

The supplied ZIP contains files with the `wssdf` board prefix:

- Front and back copper (`.gtl`, `.gbl`)
- Front and back solder mask (`.gts`, `.gbs`)
- Front and back solder paste (`.gtp`, `.gbp`)
- Front and back silkscreen (`.gto`, `.gbo`)
- Board outline (`.gm1`)
- Plated and non-plated drill files (`.drl`) and drill maps

The archive is preserved as supplied. Its file list was inspected; fabrication readiness, electrical correctness, and correspondence to the firmware pin assignments have not been verified.

## Schematic

The separately supplied local design is included as [wssdf.kicad_sch](wssdf.kicad_sch). Its symbols are embedded in the schematic; external project and PCB layout sources are not included.

![Circuit schematic](../docs/images/schematic.png)

[Scalable SVG export](../docs/images/schematic.svg).

The schematic was exported with KiCad CLI. It has not been checked against the fabrication archive for revision equivalence. Add the `.kicad_pro`, `.kicad_pcb`, custom libraries, and a schematic PDF when available.
