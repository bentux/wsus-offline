# Builds the Windows 7 manifest from the Microsoft Update Catalog only.
import cat,base64,sys
# (order, KB, catalog search query, title must contain, file name must contain, description)
ITEMS=[
 (10,"KB976932","KB976932","Service Pack 1","kb976932","Service Pack 1"),
 (20,"KB3020369","KB3020369","(KB3020369)","kb3020369","Pile de maintenance avril 2015"),
 (30,"KB3125574","KB3125574","(KB3125574)","kb3125574","Cumul de commodité (2016)"),
 (40,"KB4490628","KB4490628","Servicing Stack","kb4490628","Pile de maintenance mars 2019 (SHA-2)"),
 (50,"KB4474419","KB4474419","(KB4474419)","kb4474419","Prise en charge SHA-2"),
 (60,"KB4536952","KB4536952","Servicing Stack","kb4536952","Pile de maintenance janvier 2020"),
 (70,"KB4539601","KB4539601","Monthly Quality Rollup","kb4539601","Dernier cumul mensuel (janvier 2020 + correctif)"),
 (80,"KB4019990","KB4019990","Windows 7","kb4019990","Prérequis .NET 4.8 (D3DCompiler)"),
 (90,"NDP48","KB4503548","Microsoft .NET Framework 4.8","ndp48-x86-x64","Installation de .NET Framework 4.8"),
 (100,"KB4532941","KB4532941","Windows 7","kb4532941",".NET 4.8 cumul janvier 2020"),
 (110,"KB4532945","KB4535102","Windows 7","kb4532945",".NET 3.5.1 cumul janvier 2020"),
]
rows=[]
for order,kb,q,tsub,fsub,desc in ITEMS:
    # titles come back localized at random, so match on product and file name only
    res=[r for r in cat.search(q) if "Windows 7" in r[2]]
    fl=[(url,dig) for r in res for url,dig in cat.files(r[0])]
    for arch in ("x86","x64"):
        found=next(((url,base64.b64decode(dig).hex()) for url,dig in fl
                    if fsub in url.rsplit('/',1)[1] and (kb=="NDP48" or f"-{arch}" in url.rsplit('/',1)[1])),None)
        if not found: print("MANQUANT",kb,arch,file=sys.stderr); continue
        rows.append(f"7;{arch};{order};{kb};{found[0]};{found[1]};{desc}")
print("# os;arch;ordre;kb;url;sha1;description")
print("\n".join(rows))
