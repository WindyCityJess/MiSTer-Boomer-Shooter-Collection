"""The node graph's guards for a Half-Life SDK tree (dlls/nodes.cpp): the same fix as Gunman Chronicles' rust6a crash
(games/GunmanChronicles/pinedra/patch_arm.py, 2026-12-22), for any tree made from Valve's SDK nodes.cpp. The matching
ignores the spacing inside parentheses, so it takes both hlsdk-portable's `if( x )` (Half-Life, Opposing Force, Blue
Shift) and halflife-updated's `if (x)` (the Gunman SDK).

The flaw: FindNearestNode takes its candidates from the graph's sort tables and caches its answer without checking
that the node is inside the graph (Gunman's rust6a: node 173 of a 90-node graph); FindShortestPath checks the start node
with `> m_cNodes` (one too far) and the destination not at all; NextNodeInRoute walks the compressed route table
without bounds. A node past the end then reads m_pNodes, m_di and the route table past their ends (signal 11 in
CGraph::FindShortestPath <- FGetNodeRoute <- BuildRoute <- FindCoverSearch <- FindCover).

The guards: CheckNode leaves out a node outside 0..m_cNodes-1, a cached answer outside it counts as "no nearest node"
(-1, which every caller handles as NO_NODE); FindShortestPath answers "no path" for a start or destination outside the
graph; NextNodeInRoute answers "no route" (the current node, as for a node that cannot be reached) for a node, hull,
capability or route offset outside its range, and stops at the route table's end. Valid data takes the same path as
before. The first cases are logged on stderr ("<tag> route guard: ...", "<tag> node guard: ...").

WindyCityJess, 2026-12-23. Written with the assistance of AI.
usage: patch_nodes.py <tree> [log tag, default hlsdk]"""
import pathlib, re, sys

root = pathlib.Path(sys.argv[1])
tag = sys.argv[2] if len(sys.argv) > 2 else "hlsdk"
p = root / "dlls" / "nodes.cpp"
t = p.read_text(encoding="utf-8", errors="surrogateescape")
MARK = "MiSTer Pinedra: node graph guards"
if MARK in t:
    print("already", p); sys.exit(0)


def sub1(pattern, repl, text):
    out, n = re.subn(pattern, repl, text, flags=re.S)
    assert n == 1, (n, pattern[:70])
    return out


# 1. FindShortestPath: the start node one too far, the destination unchecked
t = sub1(r"if\s*\(\s*iStart < 0 \|\| iStart > m_cNodes\s*\)",
         "if (iStart < 0 || iStart >= m_cNodes || iDest < 0 || iDest >= m_cNodes) "
         "// MiSTer Pinedra: was iStart > m_cNodes, iDest unchecked", t)

# 2. NextNodeInRoute: the nodes, hull, capability and route offset checked before the table is read
def route_head(m):
    ind, ty = m.group(1), m.group(2)
    log = ("\t" + ind + "if (s_iPndRouteGuardLog++ < 8)\n\t" + ind + "\tfprintf(stderr, \"" + tag +
           " route guard: node %d dest %d hull %d cap %d")
    return (ind + "// " + MARK + " (Gunman Chronicles' rust6a crash read past the route table)\n" +
            ind + "static int s_iPndRouteGuardLog;\n" +
            ind + "if (iCurrentNode < 0 || iCurrentNode >= m_cNodes || iDest < 0 || iDest >= m_cNodes || iHull < 0 ||\n" +
            ind + "\tiHull >= MAX_NODE_HULLS || iCap < 0 || iCap >= 2 || !m_pRouteInfo)\n" + ind + "{\n" +
            log + " of %d nodes\\n\", iCurrentNode, iDest, iHull, iCap, m_cNodes);\n" +
            "\t" + ind + "return iCurrentNode;\n" + ind + "}\n" +
            ind + "const int iPndOffset = m_pNodes[iCurrentNode].m_pNextBestNode[iHull][iCap];\n" +
            ind + "if (iPndOffset < 0 || iPndOffset >= m_nRouteInfo)\n" + ind + "{\n" +
            log + " offset %d of %d bytes\\n\", iCurrentNode, iDest, iHull, iCap, iPndOffset, m_nRouteInfo);\n" +
            "\t" + ind + "return iCurrentNode;\n" + ind + "}\n" +
            ind + ty + "* pRoute = m_pRouteInfo + iPndOffset;\n" +
            ind + ty + "* const pPndRouteEnd = m_pRouteInfo + m_nRouteInfo;\n")


t = sub1(r"([ \t]*)((?:signed )?char)\s*\*\s*pRoute = m_pRouteInfo \+ m_pNodes\[iCurrentNode\]\.m_pNextBestNode\[iHull\]\[iCap\];\n",
         route_head, t)

# 3. the walk never past the table's end: before each phrase ...
t = sub1(r"(while\s*\(\s*nCount > 0\s*\)\s*\{\n)([ \t]*)((?:signed )?char ch = \*pRoute\+\+;)",
         lambda m: m.group(1) + m.group(2) + "if (pRoute >= pPndRouteEnd) // MiSTer Pinedra: never past the table\n" +
         m.group(2) + "\treturn iCurrentNode;\n" + m.group(2) + m.group(3), t)
# ... and before a repeat phrase's second byte
t = sub1(r"\n([ \t]*)(if\s*\(\s*nCount <= ch \+ 1\s*\))",
         lambda m: "\n" + m.group(1) + "if (pRoute >= pPndRouteEnd) // MiSTer Pinedra: the phrase's second byte inside the table too\n" +
         m.group(1) + "\treturn iCurrentNode;\n" + m.group(1) + m.group(2), t)

# 4. FindNearestNode's candidates (CheckNode) and its cache: never a node past the graph's end
t = sub1(r"(void CGraph::CheckNode\s*\(\s*Vector vecOrigin, int iNode\s*\)\s*\{\n)",
         lambda m: m.group(1) + "\tif (iNode < 0 || iNode >= m_cNodes) // MiSTer Pinedra: a sort-table entry past the graph's end\n\t{\n"
         "\t\tstatic int s_iPndCheckNodeLog;\n\t\tif (s_iPndCheckNodeLog++ < 4)\n"
         "\t\t\tfprintf(stderr, \"" + tag + " node guard: candidate node %d of %d nodes left out\\n\", iNode, m_cNodes);\n"
         "\t\treturn;\n\t}\n", t)
t = sub1(r"return m_Cache\[iHash\]\.n;",
         "return (m_Cache[iHash].n >= 0 && m_Cache[iHash].n < m_cNodes) ? m_Cache[iHash].n : -1; "
         "// MiSTer Pinedra: never a node past the end", t)

if "<stdio.h>" not in t:
    t = "#include <stdio.h> // MiSTer Pinedra: the guards' log\n" + t
p.write_text(t, encoding="utf-8", errors="surrogateescape", newline="\n")
print("ok", p)
