# Renders frames.txt with the mod's real GLSL in headless Chromium (WebGL2). Author: M4Lych
import base64, pathlib, re, sys, cv2, numpy as np
from playwright.sync_api import sync_playwright
src = pathlib.Path(sys.argv[1]).read_text()
vs, fs = re.findall(r'R"\((#version.*?)\)"', src, re.S)
atlas = base64.b64encode(pathlib.Path('atlas.raw').read_bytes()).decode()
setup = """([vs,fs,atlas])=>{const c=document.createElement('canvas');c.width=1280;c.height=720;
const g=c.getContext('webgl2',{preserveDrawingBuffer:true});
const link=(v,f)=>{const p=g.createProgram();for(const[t,s]of[[g.VERTEX_SHADER,v],[g.FRAGMENT_SHADER,f]]){const h=g.createShader(t);
g.shaderSource(h,s);g.compileShader(h);if(!g.getShaderParameter(h,g.COMPILE_STATUS))throw g.getShaderInfoLog(h);g.attachShader(p,h);}
g.linkProgram(p);return p;};
const ui=link(`#version 300 es
layout(location=0)in vec2 p;layout(location=1)in vec2 t;layout(location=2)in vec4 c;out vec2 uv;out vec4 col;
void main(){uv=t;col=c;gl_Position=vec4(p.x/640.0-1.0,1.0-p.y/360.0,0,1);}`,`#version 300 es
precision mediump float;in vec2 uv;in vec4 col;uniform sampler2D f;out vec4 o;void main(){o=vec4(col.rgb,col.a*texture(f,uv).r);}`);
const space=link(vs,fs),empty=g.createVertexArray(),vao=g.createVertexArray();g.bindVertexArray(vao);g.bindBuffer(g.ARRAY_BUFFER,g.createBuffer());
[[0,2,0],[1,2,8],[2,4,16]].forEach(([i,n,o])=>{g.enableVertexAttribArray(i);g.vertexAttribPointer(i,n,g.FLOAT,false,32,o);});
g.bindTexture(g.TEXTURE_2D,g.createTexture());g.pixelStorei(g.UNPACK_ALIGNMENT,1);
g.texImage2D(g.TEXTURE_2D,0,g.R8,512,512,0,g.RED,g.UNSIGNED_BYTE,Uint8Array.from(atob(atlas),x=>x.charCodeAt(0)));
g.texParameteri(g.TEXTURE_2D,g.TEXTURE_MIN_FILTER,g.LINEAR);
window.draw=a=>{const[t,fade,tab,cube,n]=a.slice(0,5),L=k=>g.getUniformLocation(space,k);g.useProgram(space);g.disable(g.BLEND);
g.uniform2f(L('u_res'),1280,720);g.uniform1f(L('u_time'),t);g.uniform1f(L('u_fade'),fade);g.uniform1i(L('u_tab'),tab);
g.uniform1i(L('u_cube'),cube);g.uniform1i(L('u_n'),n);g.uniform4fv(L('u_org'),a.slice(5,9));g.uniform4fv(L('u_body'),a.slice(9,137));
g.bindVertexArray(empty);g.drawArrays(g.TRIANGLES,0,3);g.enable(g.BLEND);g.blendFunc(g.SRC_ALPHA,g.ONE_MINUS_SRC_ALPHA);
g.useProgram(ui);g.bindVertexArray(vao);g.bufferData(g.ARRAY_BUFFER,new Float32Array(a.slice(138)),g.STREAM_DRAW);
g.drawArrays(g.TRIANGLES,0,a[137]);return c.toDataURL('image/png');};}"""
with sync_playwright() as p:
    b = p.chromium.launch(args=['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
    page = b.new_page(); page.evaluate(setup, [vs, fs, atlas])
    film = cv2.VideoWriter('gvidra_cinematic.mp4', cv2.VideoWriter_fourcc(*'mp4v'), 12, (1280, 720))
    for line in open('frames.txt'):
        name, *nums = line.split()
        url = page.evaluate('a=>draw(a)', [float(x) for x in nums])
        img = cv2.imdecode(np.frombuffer(base64.b64decode(url.split(',')[1]), np.uint8), 1)
        film.write(img) if name == 'film' else cv2.imwrite(f'preview_{name}.png', img)
    film.release(); b.close()
