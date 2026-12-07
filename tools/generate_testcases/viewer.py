"""Self-contained interactive HTML viewer (raw WebGL2, no network or libraries needed)."""
from __future__ import annotations

import base64
import html
import json

import numpy as np

TEMPLATE = r"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>__TITLE__</title>
<style>
html,body{margin:0;height:100%;background:#15181d;color:#d5dde6;font:13px/1.45 system-ui,Segoe UI,sans-serif;overflow:hidden}
canvas{width:100%;height:100%;display:block;touch-action:none}
#hud{position:absolute;left:14px;top:12px;max-width:430px;background:rgba(20,24,30,.82);padding:10px 14px;border-radius:8px;border:1px solid #2c333c}
#hud h1{font-size:15px;margin:0 0 4px}
#hud .st{color:#9fb0c2;font-size:12px;white-space:pre}
#hud label{display:block;margin-top:4px;cursor:pointer}
#hud img{display:block;margin-top:8px;width:220px;height:12px;image-rendering:pixelated;border:1px solid #444}
#hud .sc{display:flex;justify-content:space-between;width:220px;font-size:11px;color:#9fb0c2}
#hud button{margin-top:8px;background:#2a323c;color:#d5dde6;border:1px solid #3a444f;border-radius:5px;padding:3px 10px;cursor:pointer}
.sw{display:inline-block;width:10px;height:10px;border-radius:2px;margin-right:5px;vertical-align:-1px}
#hint{position:absolute;right:14px;bottom:10px;color:#7d8a99;font-size:12px}
</style></head><body>
<canvas id="c"></canvas>
<div id="hud">
<h1>__TITLE__</h1>
<div class="st">__INFO__</div>
<label><input type="checkbox" id="cm" checked> mesh</label>
<label><input type="checkbox" id="cp" checked> slice heatmap</label>
<label>slice opacity <input type="range" id="op" min="0" max="100" value="85"></label>
<label><input type="checkbox" id="cb" checked> highlight back faces (orange)</label>
<img id="cbar" alt="colour bar"><div class="sc"><span>w = 0 (outside)</span><span>w = 1 (inside)</span></div>
<div class="st" style="margin-top:6px"><span class="sw" style="background:#8cadd9"></span>front (outward) &nbsp;<span class="sw" style="background:#f58c2e"></span>back &nbsp;magenta w&lt;0, red w&gt;1</div>
<button id="rs">reset view</button>
</div>
<div id="hint">drag = rotate &nbsp; wheel = zoom &nbsp; shift+drag = pan</div>
<script>
const D = __DATA__;
const b64 = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
const pos = new Float32Array(b64(D.pos).buffer);
const idx = new Uint32Array(b64(D.idx).buffer);
const corners = new Float32Array(D.corners);
document.getElementById('cbar').src = 'data:image/png;base64,' + D.cbar;

const cv = document.getElementById('c');
const gl = cv.getContext('webgl2', {antialias: true});
if (!gl) { document.body.insertAdjacentHTML('beforeend', '<p style="padding:80px">WebGL2 is not available in this browser.</p>'); throw 0; }

function prog(vs, fs) {
  const p = gl.createProgram();
  for (const [t, s] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
    const sh = gl.createShader(t); gl.shaderSource(sh, s); gl.compileShader(sh);
    if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) throw gl.getShaderInfoLog(sh);
    gl.attachShader(p, sh);
  }
  gl.linkProgram(p);
  if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw gl.getProgramInfoLog(p);
  return p;
}
const meshP = prog(`#version 300 es
in vec3 p; uniform mat4 VP; out vec3 wp;
void main(){ wp = p; gl_Position = VP * vec4(p, 1.0); }`,
`#version 300 es
precision highp float; in vec3 wp; uniform vec3 eye; uniform float hi; out vec4 o;
void main(){
  vec3 n = normalize(cross(dFdx(wp), dFdy(wp)));
  vec3 v = normalize(eye - wp);
  vec3 l2 = normalize(vec3(0.5, -0.4, 0.8));
  float sh = 0.28 + 0.52 * abs(dot(n, v)) + 0.20 * abs(dot(n, l2));
  vec3 base = vec3(0.55, 0.68, 0.85);
  if (!gl_FrontFacing && hi > 0.5) base = vec3(0.96, 0.55, 0.18);
  o = vec4(base * sh, 1.0);
}`);
const planeP = prog(`#version 300 es
in vec3 p; in vec2 uv; uniform mat4 VP; out vec2 t;
void main(){ t = uv; gl_Position = VP * vec4(p, 1.0); }`,
`#version 300 es
precision highp float; in vec2 t; uniform sampler2D tex; uniform float a; out vec4 o;
void main(){ o = vec4(texture(tex, t).rgb, a); }`);

function buf(target, data) { const b = gl.createBuffer(); gl.bindBuffer(target, b); gl.bufferData(target, data, gl.STATIC_DRAW); return b; }
const mVao = gl.createVertexArray(); gl.bindVertexArray(mVao);
buf(gl.ARRAY_BUFFER, pos);
let loc = gl.getAttribLocation(meshP, 'p'); gl.enableVertexAttribArray(loc); gl.vertexAttribPointer(loc, 3, gl.FLOAT, false, 0, 0);
buf(gl.ELEMENT_ARRAY_BUFFER, idx);

const pVao = gl.createVertexArray(); gl.bindVertexArray(pVao);
const quad = new Float32Array(20);
const uvs = [0,0, 1,0, 1,1, 0,1];
for (let i = 0; i < 4; i++) { quad.set(corners.subarray(3*i, 3*i+3), 5*i); quad.set(uvs.slice(2*i, 2*i+2), 5*i+3); }
buf(gl.ARRAY_BUFFER, quad);
loc = gl.getAttribLocation(planeP, 'p'); gl.enableVertexAttribArray(loc); gl.vertexAttribPointer(loc, 3, gl.FLOAT, false, 20, 0);
loc = gl.getAttribLocation(planeP, 'uv'); gl.enableVertexAttribArray(loc); gl.vertexAttribPointer(loc, 2, gl.FLOAT, false, 20, 12);
buf(gl.ELEMENT_ARRAY_BUFFER, new Uint16Array([0,1,2, 0,2,3]));

const tex = gl.createTexture();
const img = new Image();
img.onload = () => { gl.bindTexture(gl.TEXTURE_2D, tex); gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, img);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE); draw(); };
img.src = 'data:image/png;base64,' + D.heat;

// bounds
const lo = [1e30,1e30,1e30], hiB = [-1e30,-1e30,-1e30];
for (let i = 0; i < pos.length; i += 3) for (let k = 0; k < 3; k++) { lo[k] = Math.min(lo[k], pos[i+k]); hiB[k] = Math.max(hiB[k], pos[i+k]); }
const ctr = lo.map((v, k) => (v + hiB[k]) / 2);
const rad = Math.hypot(hiB[0]-lo[0], hiB[1]-lo[1], hiB[2]-lo[2]) / 2;
const home = {yaw: -1.0, pitch: 0.5, dist: rad * 2.6, tgt: ctr.slice()};
let cam = JSON.parse(JSON.stringify(home));

function persp(f, a, n, fa) { const t = 1/Math.tan(f/2); return [t/a,0,0,0, 0,t,0,0, 0,0,(fa+n)/(n-fa),-1, 0,0,2*fa*n/(n-fa),0]; }
function sub(a,b){return [a[0]-b[0],a[1]-b[1],a[2]-b[2]];}
function cross(a,b){return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];}
function norm(a){const l=Math.hypot(...a);return a.map(x=>x/l);}
function dot(a,b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
function look(e, t, u) { const f = norm(sub(t,e)), s = norm(cross(f,u)), v = cross(s,f);
  return [s[0],v[0],-f[0],0, s[1],v[1],-f[1],0, s[2],v[2],-f[2],0, -dot(s,e),-dot(v,e),dot(f,e),1]; }
function mul(a, b) { const o = new Array(16).fill(0); for (let c=0;c<4;c++) for (let r=0;r<4;r++) for (let k=0;k<4;k++) o[c*4+r] += a[k*4+r]*b[c*4+k]; return o; }
function eyePos() { const cp = Math.cos(cam.pitch); return [cam.tgt[0]+cam.dist*cp*Math.cos(cam.yaw), cam.tgt[1]+cam.dist*cp*Math.sin(cam.yaw), cam.tgt[2]+cam.dist*Math.sin(cam.pitch)]; }

const $ = id => document.getElementById(id);
function draw() {
  const dpr = devicePixelRatio || 1, w = cv.clientWidth * dpr | 0, h = cv.clientHeight * dpr | 0;
  if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
  gl.viewport(0, 0, w, h); gl.clearColor(0.082, 0.094, 0.114, 1); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
  gl.enable(gl.DEPTH_TEST);
  const e = eyePos();
  const VP = mul(persp(0.8, w / h, rad * 0.02, rad * 40), look(e, cam.tgt, [0,0,1]));
  if ($('cm').checked) {
    gl.useProgram(meshP); gl.bindVertexArray(mVao);
    gl.uniformMatrix4fv(gl.getUniformLocation(meshP, 'VP'), false, VP);
    gl.uniform3fv(gl.getUniformLocation(meshP, 'eye'), e);
    gl.uniform1f(gl.getUniformLocation(meshP, 'hi'), $('cb').checked ? 1 : 0);
    gl.disable(gl.CULL_FACE); gl.drawElements(gl.TRIANGLES, idx.length, gl.UNSIGNED_INT, 0);
  }
  if ($('cp').checked) {
    gl.useProgram(planeP); gl.bindVertexArray(pVao);
    gl.uniformMatrix4fv(gl.getUniformLocation(planeP, 'VP'), false, VP);
    gl.uniform1f(gl.getUniformLocation(planeP, 'a'), $('op').value / 100);
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, tex); gl.uniform1i(gl.getUniformLocation(planeP, 'tex'), 0);
    gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.depthMask(false);
    gl.drawElements(gl.TRIANGLES, 6, gl.UNSIGNED_SHORT, 0);
    gl.depthMask(true); gl.disable(gl.BLEND);
  }
}
let drag = null;
cv.addEventListener('pointerdown', ev => { drag = {x: ev.clientX, y: ev.clientY, pan: ev.shiftKey || ev.button !== 0}; cv.setPointerCapture(ev.pointerId); });
cv.addEventListener('pointerup', () => drag = null);
cv.addEventListener('pointermove', ev => {
  if (!drag) return;
  const dx = ev.clientX - drag.x, dy = ev.clientY - drag.y; drag.x = ev.clientX; drag.y = ev.clientY;
  if (drag.pan) {
    const e = eyePos(), f = norm(sub(cam.tgt, e)), s = norm(cross(f, [0,0,1])), u = cross(s, f), k = cam.dist * 0.0012;
    for (let i = 0; i < 3; i++) cam.tgt[i] += (-dx * s[i] + dy * u[i]) * k;
  } else { cam.yaw -= dx * 0.006; cam.pitch = Math.max(-1.5, Math.min(1.5, cam.pitch + dy * 0.006)); }
  draw();
});
cv.addEventListener('wheel', ev => { ev.preventDefault(); cam.dist *= Math.exp(ev.deltaY * 0.0012); draw(); }, {passive: false});
for (const id of ['cm', 'cp', 'op', 'cb']) $(id).addEventListener('input', draw);
$('rs').onclick = () => { cam = JSON.parse(JSON.stringify(home)); draw(); };
addEventListener('resize', draw);
draw();
</script></body></html>
"""


def _b64(a: np.ndarray) -> str:
    return base64.b64encode(np.ascontiguousarray(a).tobytes()).decode()


def build_html(title: str, info: str, V: np.ndarray, F: np.ndarray, corners: np.ndarray,
               heat_png: bytes, cbar_png: bytes) -> str:
    data = {
        "pos": _b64(V.astype("<f4")),
        "idx": _b64(F.astype("<u4")),
        "corners": [float(x) for x in corners.astype("<f4").ravel()],
        "heat": base64.b64encode(heat_png).decode(),
        "cbar": base64.b64encode(cbar_png).decode(),
    }
    return (TEMPLATE.replace("__TITLE__", html.escape(title))
            .replace("__INFO__", html.escape(info))
            .replace("__DATA__", json.dumps(data)))
