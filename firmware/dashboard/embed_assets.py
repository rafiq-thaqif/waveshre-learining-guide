from pathlib import Path
import hashlib
root=Path(__file__).resolve().parent / "ESP32_GUI"
files=sorted(p for p in (root/"data").iterdir() if p.is_file() and p.name != "poo.gif")
expected={"config.json","index.html","iot.html","login.html","msf_logo.png","network.html","sdcard.html","shrdc_logo.png","style.css","telegram.html","telegram.json","variables.json"}
actual={p.name for p in files}
if actual!=expected:
    raise SystemExit(f"Toolkit asset mismatch. Delete stale assets: {sorted(actual-expected)}; restore missing assets: {sorted(expected-actual)}")
lines=["#pragma once", "#include <Arduino.h>", "#include <LittleFS.h>"]
for i,p in enumerate(files):
    b=p.read_bytes(); lines.append(f"static const uint8_t guiAsset{i}[] PROGMEM = {{")
    for offset in range(0,len(b),24): lines.append(",".join(f"0x{x:02x}" for x in b[offset:offset+24])+",")
    lines.append("};")
lines += ["static bool guiWriteAsset(const char* name,const uint8_t* bytes,size_t len,bool overwrite){", "  if(!overwrite && LittleFS.exists(name)) return true;", "  File f=LittleFS.open(name,FILE_WRITE); if(!f) return false;", "  size_t n=f.write(bytes,len); f.close(); if(n!=len){LittleFS.remove(name);return false;} return true;", "}", "static bool installDashboardAssets(){", "  bool ok=true;"]
for i,p in enumerate(files):
    mutable=p.suffix==".json" and p.name!="variables.json"
    # Seed settings only if missing; rewrite static assets on every new asset revision or when missing.
    lines.append(f'  ok=guiWriteAsset("/{p.name}",guiAsset{i},sizeof(guiAsset{i}),'+('false' if mutable else f'(refresh || !LittleFS.exists("/{p.name}"))')+') && ok;')
version=hashlib.sha256(b"".join(p.read_bytes() for p in files)).hexdigest()[:24]
idx=lines.index("  bool ok=true;")
lines[idx:idx]=[f'  const char* version="{version}";', '  File stamp=LittleFS.open("/.gui-assets","r"); String prior=stamp?stamp.readString():String(""); if(stamp)stamp.close();', '  bool refresh=prior!=version;']
lines+=['  if(ok && refresh){File s=LittleFS.open("/.gui-assets",FILE_WRITE); if(!s)return false; ok=s.print(version)==strlen(version);s.close();}', '  return ok;', '}']
(root/"dashboard_assets.h").write_text("\n".join(lines)+"\n")
