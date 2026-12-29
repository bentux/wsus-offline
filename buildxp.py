# Builds the Windows XP x86 manifest (French, then English) from the catalog details in data/xp_detail.json.
import json,re,base64,datetime,sys,cat
d=json.load(open('data/xp_detail.json',encoding='utf-8'))
NA=re.compile(r'x64|Embedded|XPe|POSReady|WES09|Itanium|Server 2003|Vista|Windows 7|Server 2008',re.I)
FR=re.compile(r'-fra[_.-]|fr-fr|x86fr|-fr[_.]',re.I)
EN=re.compile(r'-enu[_.-]|en-us|x86en|-en[_.]',re.I)
ANY_LANG=re.compile(r'-(enu|fra|deu|esn|ita|jpn|kor|chs|cht|ara|csy|dan|ell|fin|heb|hun|nld|nor|plk|ptb|ptg|rus|sve|trk)[_.]',re.I)
def pick(files,lang):
    own=[f for f in files if lang.search(f[0].rsplit('/',1)[1])]
    if own: return own
    return [f for f in files if not ANY_LANG.search(f[0].rsplit('/',1)[1])]
def build(os,lang,title,files):
    out=[];miss=[]
    for x in d:
        if not all(NA.search(s) for s in x['sup_by']): continue      # superseded by an XP update
        if 'Framework version 1.1' in x['title'] or 'Framework 1.0' in x['title']: continue  # .NET 1.x is not installed by this tool
        kb=(re.findall(r'KB\d+',x['title']) or ['?'])[-1]
        fs=pick(x[files],lang)
        if not fs: miss.append(f"{kb} {x[title]}"); continue
        dt=datetime.datetime.strptime(x['date'],'%d/%m/%Y').strftime('%Y%m%d')
        for u,g in fs: out.append((dt,kb,u,base64.b64decode(g).hex(),x[title]))
    out.sort()
    for i,(dt,kb,u,h,t) in enumerate(out): print(f"{os};x86;{1000+i};{kb};{u};{h};{t.replace(';',',')}")
    print(f"{os}: {len(out)} files, {len(miss)} without a file in this language",*miss,sep="\n",file=sys.stderr)
def add(os,o,kb,uid,sub,desc,lang="fr-FR,fr;q=0.9"):
    u,g=next(f for f in cat.files(uid,lang) if sub in f[0]); print(f"{os};x86;{o};{kb};{u};{base64.b64decode(g).hex()};{desc}")
SP2,SP3="7477af62-8f9b-4f32-9daf-7ab452e52396","60b990a0-6efa-47be-8f5a-7df2c402583e"
NET35,NET4="4d6e7c9c-99ba-4448-8a0a-3e8e7b84d2fa","0d076fbf-33cd-4b86-9288-ab31899b74da"
add("XP",5,"KB835935",SP2,"xpsp2_","Service Pack 2 (pour XP sans SP ou SP1)")
add("XP",10,"KB936929",SP3,"sp3-x86-fra","Service Pack 3 (SP1 ou SP2 requis)")
add("XP",30,"KB982670",NET4,"dotnetfx40_client_x86_",".NET Framework 4 Client Profile (SP3 requis)","en-US")
add("XP",31,"KB982670",NET4,"dotnetfx40lp_client_x86fr",".NET Framework 4 Client Profile, module français")
add("XP",20,"KB951847",NET35,"dotnetfx35_x86",".NET Framework 3.5 SP1")
build("XP",FR,'title','files')
add("XP-EN",5,"KB835935",SP2,"xpsp2_","Service Pack 2 (for XP without SP or SP1)","en-US")
add("XP-EN",10,"KB936929",SP3,"sp3-x86-enu","Service Pack 3 (requires SP1 or SP2)","en-US")
add("XP-EN",30,"KB982670",NET4,"dotnetfx40_client_x86_",".NET Framework 4 Client Profile (requires SP3)","en-US")
add("XP-EN",20,"KB951847",NET35,"dotnetfx35_x86",".NET Framework 3.5 SP1","en-US")
build("XP-EN",EN,'title_en','files_en')
