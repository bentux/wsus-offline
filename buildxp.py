# Builds the Windows XP (French, x86) manifest from the catalog details in data/xp_detail.json.
import json,re,base64,datetime,cat
d=json.load(open('data/xp_detail.json',encoding='utf-8'))
NA=re.compile(r'x64|Embedded|XPe|POSReady|WES09|Itanium|Server 2003|Vista|Windows 7|Server 2008',re.I)
FR=re.compile(r'-fra[_.-]|fr-fr|x86fr|-fr[_.]',re.I)
OTHER_LANG=re.compile(r'-(enu|deu|esn|ita|jpn|kor|chs|cht|ara|csy|dan|ell|fin|heb|hun|nld|nor|plk|ptb|ptg|rus|sve|trk)[_.]',re.I)
out=[];miss=[]
def pick(files):
    fr=[f for f in files if FR.search(f[0].rsplit('/',1)[1])]
    if fr: return fr
    return [f for f in files if not OTHER_LANG.search(f[0].rsplit('/',1)[1])]
for x in d:
    if not all(NA.search(s) for s in x['sup_by']): continue      # superseded by an XP update
    if 'Framework version 1.1' in x['title'] or 'Framework 1.0' in x['title']: continue  # .NET 1.x is not installed by this tool
    kb=(re.findall(r'KB\d+',x['title']) or ['?'])[-1]
    fs=pick(x['files'])
    if not fs: miss.append(f"{kb} {x['title']}"); continue
    dt=datetime.datetime.strptime(x['date'],'%d/%m/%Y').strftime('%Y%m%d')
    for u,g in fs: out.append((dt,kb,u,base64.b64decode(g).hex(),x['title']))
out.sort()
rows=[]
def add(o,kb,uid,sub,desc,lang="fr-FR,fr;q=0.9"):
    u,g=next(f for f in cat.files(uid,lang) if sub in f[0]); rows.append(f"XP;x86;{o};{kb};{u};{base64.b64decode(g).hex()};{desc}")
add(5,"KB835935","7477af62-8f9b-4f32-9daf-7ab452e52396","xpsp2_","Service Pack 2 (pour XP sans SP ou SP1)")
add(10,"KB936929","60b990a0-6efa-47be-8f5a-7df2c402583e","sp3-x86-fra","Service Pack 3 (SP1 ou SP2 requis)")
add(30,"KB982670","0d076fbf-33cd-4b86-9288-ab31899b74da","dotnetfx40_client_x86_",".NET Framework 4 Client Profile (SP3 requis)","en-US")
add(31,"KB982670","0d076fbf-33cd-4b86-9288-ab31899b74da","dotnetfx40lp_client_x86fr",".NET Framework 4 Client Profile, module français")
add(20,"KB951847","4d6e7c9c-99ba-4448-8a0a-3e8e7b84d2fa","dotnetfx35_x86",".NET Framework 3.5 SP1")
for i,(dt,kb,u,h,t) in enumerate(out): rows.append(f"XP;x86;{1000+i};{kb};{u};{h};{t.replace(';',',')}")
print("\n".join(rows))
import sys; print(len(out),"fichiers,",len(miss),"sans fichier français:",*miss,sep="\n",file=sys.stderr)
