"""Solve the fixed-force IRIT C3D8 cantilever and export the MMA result bundle."""
import csv
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def write_model(inp, deck):
    """Translate the optimizer's single-material, fully clamped cantilever INP (SI)."""
    section = ""
    clamp_dofs = set()
    counts = dict(nodes=0, elements=0, forces=0, supports=0)
    with inp.open() as source:
        for line in source:
            line = line.strip()
            if not line or line.startswith("**"):
                continue
            if line.startswith("*"):
                section = line.upper().replace(" ", "")
                continue
            fields = [part.strip() for part in line.split(",")]
            if section.startswith("*NODE,"):
                deck.write("n," + ",".join(fields) + "\n")
                counts["nodes"] += 1
            elif section.startswith("*ELEMENT,"):
                if "TYPE=C3D8," not in section + "," or len(fields) != 9:
                    raise ValueError("Expected a C3D8 element")
                deck.write("en," + ",".join(fields) + "\n")
                counts["elements"] += 1
            elif section == "*NSET,NSET=SUPPORT_NODES":
                for node in filter(None, fields):
                    deck.write(f"d,{int(node)},all,0\n")
                    counts["supports"] += 1
            elif section == "*BOUNDARY":
                name, first, last, value = fields
                if name != "SUPPORT_NODES" or float(value) != 0:
                    raise ValueError("Expected the homogeneous cantilever clamp")
                clamp_dofs.update(range(int(first), int(last) + 1))
            elif section == "*CLOAD":
                node, direction, force = fields
                if int(direction) != 2:
                    raise ValueError("Expected fixed global Y loading")
                deck.write(f"f,{int(node)},fy,{float(force):.17g}\n")
                counts["forces"] += 1
            elif section == "*ELASTIC":
                deck.write(f"mp,ex,1,{float(fields[0]):.17g}\nmp,nuxy,1,{float(fields[1]):.17g}\n")
            elif section == "*DENSITY":
                deck.write(f"mp,dens,1,{float(fields[0]):.17g}\n")
    if clamp_dofs != {1, 2, 3} or not all(counts.values()):
        raise ValueError(f"Incomplete cantilever model: {counts}, clamp DOFs {clamp_dofs}")


POST = """
finish
/solu
antype,static
nlgeom,off
solve
finish
/post1
set,last
etable,energy,sene
etable,volume,volu
*get,nn,node,0,num,max
*get,ne,elem,0,num,max
*dim,nd,array,nn,5
*dim,el,array,ne,4
*vfill,nd(1,1),ramp,1,1
*vget,nd(1,2),node,1,u,x
*vget,nd(1,3),node,1,u,y
*vget,nd(1,4),node,1,u,z
*vget,nd(1,5),node,1,nsel
*vfill,el(1,1),ramp,1,1
*vget,el(1,2),elem,1,etab,energy
*vget,el(1,3),elem,1,etab,volume
*vget,el(1,4),elem,1,esel
*cfopen,nodes,txt
*vmask,nd(1,5)
*vwrite,nd(1,1),nd(1,2),nd(1,3),nd(1,4)
(f12.0,3(1x,e24.16))
*cfclos
*cfopen,elements,txt
*vmask,el(1,4)
*vwrite,el(1,1),el(1,2),el(1,3)
(f12.0,2(1x,e24.16))
*cfclos
*get,totmass,elem,0,mtot,x
*cfopen,mass,txt
*vwrite,totmass
(e24.16)
*cfclos
finish
/exit,nosav
"""


def solve(executable, inp, summary):
    with tempfile.TemporaryDirectory(prefix="irit-mapdl-") as temp:
        folder = Path(temp)
        with (folder / "model.inp").open("w") as deck:
            deck.write("/nopr\n/prep7\netcontrol,suggestion\net,1,185\nkeyopt,1,2,0\n")
            write_model(inp, deck)
            deck.write(POST)
        result = subprocess.run([executable, "-b", "-smp", "-np", "4", "-j", "beam",
                                 "-i", "model.inp", "-o", "solve.out"], cwd=folder)
        if (folder / "solve.out").is_file():
            shutil.copyfile(folder / "solve.out", "mapdl-solve.out")
        result.check_returncode()
        with (folder / "nodes.txt").open() as nodes, open("Displacements.csv", "w", newline="") as output:
            writer = csv.writer(output)
            writer.writerow(("NodeID", "Ux", "Uy", "Uz"))
            for line in nodes:
                node, x, y, z = line.split()
                writer.writerow((int(float(node)), x, y, z))
        with (folder / "elements.txt").open() as elements, open("Strain Energy.txt", "w") as energy, \
                open("Volume.txt", "w", encoding="utf-8") as volume:
            energy.write("Element Number\tStrain Energy (mJ)\n")
            volume.write("Element Number\tVolume (mm³)\n")
            for line in elements:
                element, u, v = map(float, line.split())
                energy.write(f"{int(element)}\t{u * 1000:.17g}\n")
                volume.write(f"{int(element)}\t{v * 1e9:.17g}\n")
        mass = float((folder / "mass.txt").read_text())
        summary.write_text(f"# ,P1 - Geometry Mass [kg]\nName,P1\nDP 0,{mass:.17g}\n")


if __name__ == "__main__":
    exe, model, parameters = sys.argv[1:]
    solve(exe, Path(model), Path(parameters))
