import re,html,sys,json,urllib.request,urllib.parse
B="https://www.catalog.update.microsoft.com/"
def get(u,data=None,lang="fr-FR,fr;q=0.9"):
    # the catalog picks file languages from Accept-Language: French XP files need "fr"
    return urllib.request.urlopen(urllib.request.Request(u,data=data,headers={"User-Agent":"Mozilla/5.0","Accept-Language":lang}),timeout=60).read().decode('utf-8','replace')
def search(q):
    return parse(get(B+"Search.aspx?q="+urllib.parse.quote(q)))
def parse(s):
    out=[]
    for m in re.finditer(r'<tr id="([0-9a-f-]{36})_R\d+"[^>]*>(.*?)</tr>',s,re.S):
        cells=[html.unescape(re.sub(r'<[^>]+>','',c)).strip() for c in re.findall(r'<td[^>]*>(.*?)(?=</td>|$)',m.group(2),re.S)]
        cells=[re.sub(r'\s+',' ',c) for c in cells]
        out.append((m.group(1),cells[1],cells[2],cells[3],cells[4],cells[6].split(' ')[0]+' '+cells[6].split(' ')[1] if len(cells)>6 else ''))
    return out
def files(uid,lang="fr-FR,fr;q=0.9"):
    d='updateIDs='+urllib.parse.quote(json.dumps([{"size":0,"languages":"","uidInfo":uid,"updateID":uid}]))
    s=get(B+"DownloadDialog.aspx",d.encode(),lang)
    urls=re.findall(r"files\[\d+\]\.url = '([^']*)'",s)
    dig=re.findall(r"files\[\d+\]\.digest = '([^']*)'",s)
    return list(zip(urls,dig))
if __name__=="__main__":
    if sys.argv[1]=="s":
        for r in search(" ".join(sys.argv[2:])): print(" | ".join(r))
    else:
        for f in files(sys.argv[2]): print(*f)

def search_all(q):
    """All result pages; the catalog caps a query at 1000 rows (40 pages)."""
    rows=[]
    for p in range(40):
        s=get(B+"Search.aspx?q="+urllib.parse.quote(q)+("&p=%d"%p if p else ""))
        rows+=parse(s)
        if 'nextPageLinkText' not in s: break
    return rows
