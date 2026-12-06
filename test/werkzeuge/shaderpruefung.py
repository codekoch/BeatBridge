"""Baut eine Pruefseite, die jeden Szenen-Shader der Seite uebersetzt und Fehler meldet.

Grund: Ein GLSL-Fehler faellt sonst erst auf, wenn die Szene im Betrieb an die Reihe
kommt - dann steht der Visualizer mitten im Lied.
"""
import io
import json
import os
import re

PROJ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # Projektordner, zwei Ebenen ueber test\werkzeuge
SEITE = os.path.join(PROJ, "web", "beat-visualizer.html")
AUS = os.path.join(PROJ, "test", "werkzeuge", "shaderpruefung.html")

s = io.open(SEITE, encoding="utf-8").read()

# HEAD (Praeambel mit Uniforms und Hilfsfunktionen) und MAIN aus der Seite holen
m = re.search(r"const HEAD=\(DERIV\?[^`]*`(.*?)`;", s, re.S)
assert m, "HEAD nicht gefunden"
head = m.group(1)
m = re.search(r"const MAIN=`(.*?)`;", s, re.S)
assert m, "MAIN nicht gefunden"
main = m.group(1)

# Alle Szenen aus dem MODES-Array
szenen = re.findall(r"\{name:'([^']+)',src:`(.*?)`\}", s, re.S)
print("%d Szenen gefunden" % len(szenen))

daten = json.dumps([{"name": n, "src": src} for n, src in szenen])

html = """<!doctype html>
<html lang="de"><head><meta charset="utf-8"><title>Shader-Pruefung</title>
<style>body{font-family:system-ui,sans-serif;background:#111;color:#eee;padding:1rem}
pre{white-space:pre-wrap;background:#1c1c1c;padding:.5rem;border-left:3px solid #c33}
.ok{color:#5c5}.bad{color:#f66;font-weight:bold}</style></head>
<body><h1>Shader-Pruefung</h1><div id="out">laeuft...</div>
<script>
const HEAD=%s;
const MAIN=%s;
const SZENEN=%s;
const VS='attribute vec2 a;varying vec2 vUv;void main(){vUv=a*.5+.5;gl_Position=vec4(a,0.,1.);}';
const cv=document.createElement('canvas');
const gl=cv.getContext('webgl');
const out=document.getElementById('out');
let txt='',fehler=0;
function compile(type,src){
  const sh=gl.createShader(type);
  gl.shaderSource(sh,src);gl.compileShader(sh);
  if(!gl.getShaderParameter(sh,gl.COMPILE_STATUS)){
    const log=gl.getShaderInfoLog(sh);gl.deleteShader(sh);return log;
  }
  gl.deleteShader(sh);return null;
}
for(const sz of SZENEN){
  const src=HEAD+sz.src+MAIN;
  const log=compile(gl.FRAGMENT_SHADER,src);
  if(log){fehler++;txt+='<p class="bad">FEHLER in '+sz.name+'</p><pre>'+log.replace(/[<>&]/g,c=>({'<':'&lt;','>':'&gt;','&':'&amp;'}[c]))+'</pre>';}
  else txt+='<div class="ok">ok: '+sz.name+'</div>';
}
out.innerHTML='<h2>'+(fehler?fehler+' Szene(n) mit Fehler':'alle '+SZENEN.length+' Szenen uebersetzen fehlerfrei')+'</h2>'+txt;
document.title=fehler?('FEHLER: '+fehler):'alles ok';
</script></body></html>
""" % (json.dumps(head), json.dumps(main), daten)

io.open(AUS, "w", encoding="utf-8", newline="").write(html)
print("Pruefseite:", AUS)
