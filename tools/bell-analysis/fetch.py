"""Fetch crossing-bell recordings for acoustic analysis.
Freesound: the public preview MP3 named on each sound page. Commons: the original file.
Usage: python fetch.py <outdir>
"""
import json, re, sys, time, urllib.parse, urllib.request
from pathlib import Path

UA = {"User-Agent": "bell-analysis-script/1.0 (personal acoustic analysis)"}
out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)

FREESOUND = {  # id: label
    263395: "us_mech_scotcampbell",
    38326: "us_mech_bansemer",
    737301: "us_ebell_safetran_weenybeany",
    720564: "ca_ebell_wch_chungus",
    753073: "fr_albi_sadiquecat",
    457125: "ca_toronto_mycompasstv",
    438792: "us_oldstyle_craigsmith",
}
COMMONS = {
    "File:Bue Laeutewerk zweifach.ogg": "de_laeutewerk_mech",
    "File:BÜ DE, Schrankensignal, 5.ogg": "de_schrankensignal",
    "File:Level crossing Belgium 2022.ogg": "be_2022",
    "File:Level crossing in Japan - Tokyo - near Ebaramachi Station - 2022 Oct 24.ogg": "jp_tokyo",
    "File:BÜ TSB Waldkrankenhaus.ogg": "de_tsb_bell",
}

def get(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60).read()

meta = {}
for sid, label in FREESOUND.items():
    url = f"https://freesound.org/s/{sid}/"
    try:
        html = get(url).decode("utf-8", "replace")
        m = re.search(r'https://cdn\.freesound\.org/previews/[^"\']+-hq\.mp3', html)
        lic = re.search(r'creativecommons\.org/(publicdomain/zero|licenses/[a-z-]+)/[\d.]+', html)
        title = re.search(r"<title>(.*?)</title>", html, re.S)
        if not m:
            print("no preview", sid); continue
        data = get(m.group(0))
        (out / f"{label}.mp3").write_bytes(data)
        meta[label] = {"source": url, "file": m.group(0), "license": lic.group(0) if lic else "?",
                       "title": title.group(1).strip() if title else ""}
        print("ok", label, len(data), meta[label]["license"])
    except Exception as e:
        print("ERR", sid, e)
    time.sleep(2)

titles = "|".join(COMMONS)
api = ("https://commons.wikimedia.org/w/api.php?action=query&prop=imageinfo&iiprop=url|extmetadata"
       "&format=json&titles=" + urllib.parse.quote(titles))
pages = json.loads(get(api))["query"]["pages"].values()
for p in pages:
    label = COMMONS[p["title"]]
    ii = p["imageinfo"][0]
    try:
        data = get(ii["url"])
        ext = ii["url"].rsplit(".", 1)[-1]
        (out / f"{label}.{ext}").write_bytes(data)
        meta[label] = {"source": ii["descriptionurl"], "file": ii["url"],
                       "license": ii["extmetadata"]["LicenseShortName"]["value"], "title": p["title"]}
        print("ok", label, len(data), meta[label]["license"])
    except Exception as e:
        print("ERR", label, e)
    time.sleep(3)

(out / "sources.json").write_text(json.dumps(meta, indent=1, ensure_ascii=False), encoding="utf-8")
