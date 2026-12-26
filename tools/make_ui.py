import re,json,pathlib
root=pathlib.Path(__file__).resolve().parent.parent
def load(p):
    s=re.sub(r'("(?:\\.|[^"\\])*")|//[^\n]*|/\*.*?\*/',lambda m:m.group(1) or '',pathlib.Path(p).read_text(),flags=re.S)
    return json.loads(re.sub(r',(\s*[}\]])',r'\1',s))
d=load(root/'tools/base_start_screen.json')
def rect(c,size=("100%","100%"),layer=1):
    return {"type":"custom","renderer":"gradient_renderer","color1":c,"color2":c,"size":list(size),"layer":layer}
def face(fill,edge,txt):
    return {"type":"panel","controls":[{"edge":rect(edge)},{"fill":rect(fill,("100% - 2px","100% - 2px"),2)},
        {"text":{"type":"label","text":"$gv_text","color":txt,"shadow":True,"layer":5}}]}
GOLD=[0.86,0.72,0.38,1]; WHITE=[1,1,1]
d["gv_button"]={"type":"button","$gv_text|default":"","$gv_fill|default":[0.04,0.05,0.09,0.86],"$gv_edge|default":[0.25,0.27,0.34,0.9],
 "$gv_hover|default":[0.14,0.16,0.24,0.95],"size":[70,20],"focus_enabled":True,"sound_name":"random.click","sound_volume":1.0,
 "default_control":"default","hover_control":"hover","pressed_control":"pressed",
 "button_mappings":[{"from_button_id":"button.menu_select","to_button_id":"$pressed_button_name","mapping_type":"pressed"},
                    {"from_button_id":"button.menu_ok","to_button_id":"$pressed_button_name","mapping_type":"focused"}],
 "controls":[{"default":face("$gv_fill","$gv_edge",WHITE)},{"hover":face("$gv_hover",GOLD,WHITE)},{"pressed":face("$gv_hover",GOLD,[1,0.9,0.6])}]}
def btn(name,text,cmd,size,**more):
    return {name+"@start.gv_button":{"$gv_text":text,"$pressed_button_name":cmd,"size":list(size),**more}}
def at(corner,offset,**more): return {"anchor_from":corner,"anchor_to":corner,"offset":offset,**more}
GREEN={"$gv_fill":[0.22,0.47,0.24,0.97],"$gv_edge":[0.45,0.72,0.42,1],"$gv_hover":[0.3,0.62,0.3,1]}
play=btn("play","START GAME","$play_button_target",(132,36),default_focus_precedence=1,**GREEN)
top={"type":"stack_panel","orientation":"horizontal","size":[132,18],"controls":[
    {"mode":{"type":"panel","size":[72,18],"controls":[{"bg":rect([0.08,0.2,0.12,0.95])},{"t":{"type":"label","text":"OFFLINE GAME","layer":3,"font_scale_factor":0.8}}]}},
    btn("change","CHANGE","button.menu_servers",(60,18),**{"$gv_fill":[0.08,0.2,0.12,0.95]})]}
start_box={"type":"stack_panel","size":[132,54],"layer":5,**at("bottom_left",[8,-6]),"controls":[{"top":top},play]}
bar={"type":"stack_panel","orientation":"horizontal","size":[226,20],"layer":5,**at("bottom_right",[-6,-6]),"controls":[
    btn("market","Marketplace","button.menu_store",(82,20)),{"g1":{"type":"panel","size":[4,4]}},
    btn("settings","Settings","button.menu_settings",(78,20)),{"g2":{"type":"panel","size":[4,4]}},
    btn("exit","Exit","button.menu_exit",(58,20),ignored="(not $can_quit)")]}
season={"type":"panel","size":[124,30],"layer":5,**at("top_right",[-8,34]),"controls":[
    btn("card","","button.menu_achievements",(124,30),**{"$gv_edge":[0.62,0.24,0.18,1]}),
    {"title":{"type":"label","text":"Season 1","layer":8,**at("top_left",[8,5])}},
    {"name":{"type":"label","text":"GVIDRA ADVENTURE","color":[0.45,0.6,1],"layer":8,"font_scale_factor":0.8,**at("bottom_left",[8,-5])}}]}
# keeps the doll where it was; the button sits right under it
hero={"type":"panel","size":["50% - 75px",20],"layer":6,"anchor_from":"bottom_right","anchor_to":"bottom_right","offset":[100,"-13% + 18px"],
      "controls":[btn("hero","HERO SETTINGS","button.to_profile_screen",(92,20),anchor_from="center",anchor_to="center")]}
keep=[c for c in d["start_screen_content"]["controls"] if not next(iter(c)).startswith("main_buttons_and_title_panel")]
d["start_screen_content"]["controls"]=keep+[{"gv_start":start_box},{"gv_bar":bar},{"gv_season":season},{"gv_hero":hero}]
(root/'override/ui/start_screen.json').write_text(json.dumps(d,indent=1))
# light text for the darkened panels
g=load('/tmp/bs/resource_pack/ui/_global_variables.json'); out={}
for k,v in g.items():
    if 'text' in k and isinstance(v,list) and len(v)>=3 and all(isinstance(x,(int,float)) for x in v[:3]) and max(v[:3])<0.45 and max(v[:3])-min(v[:3])<0.08:
        out[k]=[0.88,0.88,0.92]+v[3:]
(root/'override/ui/_global_variables.json').write_text(json.dumps(out,indent=1))
print('start controls',[next(iter(c)) for c in d["start_screen_content"]["controls"]]); print(len(out),'text colors')

# ---- every other screen, generated from the game's own UI sources
import sys,shutil
V=pathlib.Path(sys.argv[1] if len(sys.argv)>1 else '/tmp/uf/ui_file')
for old in (root/'override/ui').rglob('*.json'):
    if old.name not in ('start_screen.json','_global_variables.json'): old.unlink()
SKIP={'start_screen.json','_global_variables.json','_ui_defs.json'}
PAPER=('book','sign','cartography','map')
GOLDLINE=[0.78,0.64,0.36,0.95]
def line(c,size,corner,layer=8):
    return {"type":"custom","renderer":"gradient_renderer","color1":c,"color2":c,"size":size,"anchor_from":corner,"anchor_to":corner,"layer":layer}
def grey(v,lo,hi): return isinstance(v,list) and len(v)>=3 and all(isinstance(x,(int,float)) for x in v[:3]) and lo<=max(v[:3])<=hi and max(v[:3])-min(v[:3])<0.08
def restyle(x,hud):
    hit=0
    if isinstance(x,dict):
        label=x.get('type')=='label' or 'text' in x
        tex=str(x.get('texture',''))
        size=x.get('size')
        backdrop=tex.lower() in('textures/ui/white','textures/ui/white_background') and isinstance(size,list) and all('100%' in str(n) for n in size)
        for k,v in x.items():
            if not hud and 'color' in k and grey(v,0,0.45) and ('text' in k or (k=='color' and label)):
                x[k]=[0.88,0.88,0.92]+v[3:]; hit+=1
            elif not hud and k=='color' and backdrop and grey(v,0.5,1.0):
                x[k]=[0.15,0.17,0.25]+v[3:]; hit+=1
            else: hit+=restyle(v,hud)
    elif isinstance(x,list):
        for i in x: hit+=restyle(i,hud)
    return hit
files={}; total=0
for f in sorted(V.rglob('*.json')):
    rel=f.relative_to(V).as_posix()
    if f.name in SKIP or f.name.startswith(PAPER): continue
    src=load(f); changed={}
    for k,v in src.items():
        if k=='namespace': continue
        n=restyle(v,f.name=='hud_screen.json')
        if n: changed[k]=v; total+=n
    if changed: files[rel]={"namespace":src.get('namespace'),**changed}
common=load(V/'ui_common.json'); extra=files.setdefault('ui_common.json',{"namespace":"common"})
def take(k): 
    name=next(n for n in common if n.split('@')[0]==k)
    if name not in extra: extra[name]=json.loads(json.dumps(common[name]))
    return extra[name]
# shared dark backdrop behind menus
bg=take('screen_background')
bg['controls']=[{"gv_shade":{"type":"custom","renderer":"gradient_renderer","color1":[0.04,0.06,0.13,0.82],"color2":[0.01,0.01,0.03,0.92],"size":["100%","100%"],"layer":1}},
                {"gv_line":line(GOLDLINE,["100%",1],"top_left",2)}]
# gold frame on every window built from common_panel
panel=take('common_panel')
marks=[{"gv_top":line(GOLDLINE,["100% - 8px",1],"top_middle")},{"gv_bottom":line(GOLDLINE,["100% - 8px",1],"bottom_middle")}]
for c in ('top_left','top_right','bottom_left','bottom_right'):
    marks+=[{f"gv_{c}_w":line(GOLDLINE,[9,2],c)},{f"gv_{c}_h":line(GOLDLINE,[2,9],c)}]
panel['controls']=panel['controls']+marks
take('top_bar')['controls']=[{"gv_edge":line(GOLDLINE,["100%",1],"bottom_left")}]
h=take('horizontal_divider')['controls'][0]['divider_image']; h['color']=GOLDLINE[:3]; h['alpha']=0.85
d=take('section_divider')['controls'][1]['divider_parent']['controls'][0]['divider']; d['color']=GOLDLINE[:3]; d['alpha']=0.55
# smoother screen transitions
for k,v in common.items():
    name=k.split('@')[0]
    if name.startswith(('screen_entrance_animation','screen_exit_animation')) and name.endswith('_offset') and 'no_' not in name:
        v=dict(v); v['duration']=0.28; v['easing']='out_quart'
        for end in ('from','to'):
            if isinstance(v[end][0],str): v[end]=[v[end][0].replace('25%','7%'),0]
        extra[k]=v
# structural changes in shared templates
def edit(file,key):
    src=load(V/file); name=next(n for n in src if n.split('@')[0]==key)
    d=files.setdefault(file,{"namespace":src['namespace']})
    if name not in d: d[name]=json.loads(json.dumps(src[name]))
    return d[name]
# every button: gold rule underneath, gold side bar while hovered or pressed
b=edit('ui_template_buttons.json','new_ui_button_panel')
b['$hover_state|default']=False; b['$pressed_state|default']=False
rule=line(GOLDLINE,["100% - 4px",1],"bottom_middle",6); rule['ignored']="(not $border_visible)"; rule['alpha']=0.7
bar=line([1,0.82,0.42,1],[3,"100% - 4px"],"left_middle",7); bar['ignored']="(not ($hover_state or $pressed_state))"
b['controls']=b['controls']+[{"gv_rule":rule},{"gv_bar":bar}]
# pause menu: gold edge and slide-in
m=edit('pause_screen.json','left_buttons_panel')
m['controls']=m['controls']+[{"gv_edge":line(GOLDLINE,[2,"100%"],"right_middle",6)}]
files['pause_screen.json']['gv_pause_in']={"anim_type":"offset","easing":"out_quart","duration":0.35,"from":["-30%",0],"to":[0,0]}
m['anims']=["@pause.gv_pause_in"]
VERSION='2.4.0'
def label(text,corner,offset,**more):
    return {"type":"label","text":text,"color":[1,1,1],"shadow":True,"layer":10,"anchor_from":corner,"anchor_to":corner,"offset":offset,**more}
# pause menu: title and actions left, character in the middle, shortcuts bottom right
def slot(name,ref,w,h): return {name+"_slot":{"type":"panel","size":[w,h],"controls":[{name+"@"+ref:{}}]}}
def gap(n): return {f"gv_gap{n}":{"type":"panel","size":[4,4]}}
pc=edit('pause_screen.json','pause_screen_content')
keepers=[c for c in pc['controls'] if next(iter(c)).split('@')[0] in ('top_right_panel','gamepad_helpers','keyboard_helpers')]
pc['controls']=[
 {"gv_title":label("PAUSE","top_left",[10,8],font_scale_factor=2.0)},
 {"gv_left":{"type":"stack_panel","size":[140,66],"anchor_from":"bottom_left","anchor_to":"bottom_left","offset":[8,-8],"layer":4,"controls":[
     {"gv_ach_slot":{"type":"panel","size":[140,30],"controls":[{"gv_ach@pause.pause_button_template":{"$pressed_button_name":"button.menu_achievements","$button_text":"Achievements","ignored":"$achievements_ignored"}}]}},gap(1),slot("gv_continue","pause.return_to_game_button",140,32)]}},
 {"gv_name":label("#playername","bottom_middle",[0,-38],bindings=[{"binding_name":"#playername"}])},
 {"skin_panel@pause.skin_panel":{"layer":1,"anchor_from":"bottom_middle","anchor_to":"bottom_middle","offset":[0,-10]}},
 {"gv_bar":{"type":"stack_panel","orientation":"horizontal","size":[248,30],"anchor_from":"bottom_right","anchor_to":"bottom_right","offset":[-8,-8],"layer":4,"controls":[
     slot("gv_store","pause.store_button",80,30),gap(2),slot("gv_settings","pause.settings_button",80,30),gap(3),slot("gv_quit","pause.quit_button",80,30)]}},
]+keepers
# world / server / realm loading: heading and community footer
lp=edit('progress_screen.json','progress_content_panel')
lp['controls']=lp['controls']+[{"gv_title":label("LOADING","top_left",[10,8],font_scale_factor=2.0)},
    {"gv_footer":label(f"GVidra-{VERSION}  discord.gg/YJscqJknMZ","bottom_left",[8,-6])}]
# let the world show through in-game menus
files['ui_common.json']['screen_background']['controls'][0]['gv_shade'].update(color1=[0.02,0.02,0.05,0.45],color2=[0,0,0,0.7])
gvars=json.loads((root/'override/ui/_global_variables.json').read_text())
for k,v in gvars.items():
    if v[:3]==[0.88,0.88,0.92]: gvars[k]=[1,1,1]+v[3:]
# chat: welcome line with player name above the messages, support link above the input
ms=edit('chat_screen.json','messages_scrolling_panel'); ms['size']=["100%-2px","100%-72px"]; ms['offset']=[2,-38]
cc=edit('chat_screen.json','chat_screen_content')
cc['controls']=cc['controls']+[
 {"gv_welcome":label("Welcome to GVidra-"+VERSION+"!","top_left",[6,24])},
 {"gv_who":label("#playername","top_right",[-6,24],color=[0.96,0.8,0.45],bindings=[{"binding_name":"#playername"}])},
 {"gv_report":label("Report issues at discord.gg/YJscqJknMZ","bottom_left",[6,-28],font_scale_factor=0.8)}]
for name,data in files.items():
    out=root/'override/ui'/name; out.parent.mkdir(parents=True,exist_ok=True); out.write_text(json.dumps(data,indent=1))
# gold titles and gold text on hovered buttons
gv=gvars
full=load(V/'_global_variables.json')
for k in ('$title_text_color','$pocket_title_text_color','$light_button_hover_text_color','$light_button_pressed_text_color'):
    if k in full: gv[k]=[0.96,0.8,0.45]
(root/'override/ui/_global_variables.json').write_text(json.dumps(gv,indent=1))
print(len(files),'ui files restyled,',total,'colour changes')
# start screen panels slide into place
s=json.loads((root/'override/ui/start_screen.json').read_text())
def slide(name,frm,to,dur):
    s[name]={"anim_type":"offset","easing":"out_back","duration":dur,"from":frm,"to":to}
    return ["@start."+name]
for c in s['start_screen_content']['controls']:
    k,v=next(iter(c.items()))
    if k=='gv_start': v['anims']=slide('gv_in_start',[-160,-6],[8,-6],0.6)
    if k=='gv_bar': v['anims']=slide('gv_in_bar',[-6,40],[-6,-6],0.7)
    if k=='gv_season': v['anims']=slide('gv_in_season',[150,34],[-8,34],0.65)
(root/'override/ui/start_screen.json').write_text(json.dumps(s,indent=1))
print(len(files),'screen files:',[n for n in files if any(w in n for w in ('loading','play_','chat','inventory','pause','craft','progress','settings'))])

# ---- which UI textures get the dungeon recolor: grey, stretchable panels
from PIL import Image
T=pathlib.Path('/tmp/bs/resource_pack/textures/ui'); names=[]
for p in sorted(T.glob('*.png')):
    n=p.stem
    extra_tex=n.startswith(('hotbar_','selected_hotbar','toggle_','slider_','checkbox_','header','radio','StoreTopBar'))
    if not extra_tex and not p.with_suffix('.json').exists() and not n.startswith('cell_image'): continue
    if any(w in n.lower() for w in ('focus','overlay','loading','progress','book_page','white','glyph','icon')): continue
    try: px=[c for c in Image.open(p).convert('RGBA').getdata() if c[3]>0]
    except OSError: continue
    if px and (extra_tex or (sum(max(c[:3])-min(c[:3])<=18 for c in px)/len(px)>0.6 and sum(sum(c[:3])/3 for c in px)/len(px)>60)): names.append(n)
(root/'override/theme_textures.txt').write_text('\n'.join(names)+'\n')
print(len(names),'themed textures')

# button skins must pass the theme filter whatever their original colour
skins=[p.stem for p in T.glob('*.png') if p.with_suffix('.json').exists() and 'button' in p.stem.lower() or p.stem.startswith('slider_button')]
skins=[n for n in skins if not any(w in n for w in ('red','purple','sale_','coin','beacon','trade'))]
(root/'override/theme_textures.txt').write_text('\n'.join(sorted(set(names)|set(skins)))+'\n')
gv=json.loads((root/'override/ui/_global_variables.json').read_text())
for k in full:
    if 'locked_text_color' in k: gv[k]=[0.62,0.62,0.68]
    elif k.startswith('$light_button') and k.endswith('default_text_color'): gv[k]=[1,1,1]
(root/'override/ui/_global_variables.json').write_text(json.dumps(gv,indent=1))
print(len(skins),'button skins')

# ---- layouts after the player's sketches (can be switched off in the Mod Menu)
L=root/'layouts/ui'; L.mkdir(parents=True,exist_ok=True)
def part(file,key):
    src=load(V/file); name=next(n for n in src if n.split('@')[0]==key); return src['namespace'],name,json.loads(json.dumps(src[name]))
def corner(a,off): return {"anchor_from":a,"anchor_to":a,"offset":off}
# loading: title text and bar bottom right, leave button top right
ns,tk,title=part('progress_screen.json','title_panel'); _,bk,buttons=part('progress_screen.json','button_panel')
title['controls']=[{"progress_title_text@progress.progress_title_text":corner("bottom_right",[-12,-44])},
                   {"progress_bar_text@progress.progress_bar_text":corner("bottom_right",[-12,-26])},
                   {"progress_bar@progress.progress_bar":corner("bottom_right",[-12,-12])}]
buttons['controls']=[{"cancel_button@progress.cancel_button":{**corner("top_right",[-10,8]),"size":[100,26]}}]
(L/'progress_screen.json').write_text(json.dumps({"namespace":ns,tk:title,bk:buttons},indent=1))
# phone inventory: character/armor/crafting on the left, items in the middle, categories beside them
ns,key,both=part('inventory_screen_pocket.json','both_panels')
by={next(iter(c)).split('@')[0]:c for c in both['controls']}
both['controls']=[by[n] for n in ('right_tab_navigation_panel_pocket','right_panel','offset_panel','left_panel','left_tab_navigation_panel_pocket')]
(L/'inventory_screen_pocket.json').write_text(json.dumps({"namespace":ns,key:both},indent=1))
# pause menu pieces arrive one after another
pz=json.loads((root/'override/ui/pause_screen.json').read_text())
key=next(k for k in pz if k.split('@')[0]=='pause_screen_content')
def fly(name,frm,to,dur):
    pz[name]={"anim_type":"offset","easing":"out_back","duration":dur,"from":frm,"to":to}; return ["@pause."+name]
for c in pz[key]['controls']:
    k,v=next(iter(c.items()))
    if k=='gv_left': v['anims']=fly('gv_fly_left',[-170,-8],[8,-8],0.45)
    if k=='gv_bar': v['anims']=fly('gv_fly_bar',[-8,50],[-8,-8],0.6)
    if k=='gv_title': v['anims']=fly('gv_fly_title',[10,-40],[10,8],0.5)
(root/'override/ui/pause_screen.json').write_text(json.dumps(pz,indent=1))
tabs=[p.stem for p in T.glob('Tab*.png')]
with open(root/'override/theme_textures.txt','a') as f: f.write('\n'.join(sorted(tabs))+'\n')
print(len(tabs),'tab skins; layouts written')

# ---- dark surfaces through JSON: tint every image that paints a button, panel, tab or slot.
# (Swapping the PNG files never reached the game; the JSON merge does.)
import re
BUTTON=[0.11,0.13,0.20]; PANEL=[0.16,0.17,0.25]; CELL=[0.25,0.28,0.38]
KIND=[(re.compile(r'cell_image'),CELL),
      (re.compile(r'button_borderless|NormalButton|classic-button|recipe_book_.*button|disabledButton|button_dark|pocket_button|TabTop|TabLeft|TabRight'),BUTTON),
      (re.compile(r'dialog_background|recipe_back|recipe_book_pane|StoreTopBar|edit_box|background_panel|menubackground|pause_screen_border|header_bar|ScrollRail'),PANEL)]
TEMPLATES={'button_image':BUTTON,'locked_button_image':BUTTON,'tab_image':BUTTON,'dialog_background_hollow_common':PANEL}
def tint(x,name=''):
    hit=0
    if isinstance(x,dict):
        t=x.get('texture'); colour=None
        if isinstance(t,str):
            if t.startswith('textures/ui/'):
                base=t[12:]; colour=next((c for r,c in KIND if r.search(base)),None)
            elif t.startswith('$'): colour=TEMPLATES.get(name)
        old=x.get('color')
        if colour and (old is None or (isinstance(old,list) and min(old[:3])>0.9)):
            x['color']=colour; hit+=1
        for k,v in x.items(): hit+=tint(v,k.split('@')[0])
    elif isinstance(x,list):
        for i in x:
            if isinstance(i,dict) and len(i)==1:
                k,v=next(iter(i.items())); hit+=tint(v,k.split('@')[0])
            else: hit+=tint(i,name)
    return hit
painted=0
for f in sorted(V.rglob('*.json')):
    rel=f.relative_to(V).as_posix()
    if f.name in ('_ui_defs.json','_global_variables.json') or f.name.startswith(PAPER): continue
    out=root/'override/ui'/rel; src=load(f)
    cur=json.loads(out.read_text()) if out.exists() else {"namespace":src.get('namespace')}
    pool=dict(src)
    for k,v in cur.items():
        stem=k.split('@')[0]
        for old in [o for o in pool if o.split('@')[0]==stem and o!=k]: del pool[old]
        pool[k]=v
    for k,v in pool.items():
        if k=='namespace' or not isinstance(v,dict): continue
        v=json.loads(json.dumps(v)); n=tint(v,k.split('@')[0])
        if n: cur[k]=v; painted+=n
    if len(cur)>1: out.parent.mkdir(parents=True,exist_ok=True); out.write_text(json.dumps(cur,indent=1))
for f in (root/'layouts/ui').glob('*.json'):
    d=json.loads(f.read_text()); tint(d); f.write_text(json.dumps(d,indent=1))

# chat becomes a framed window; inventory gets a heading
def patch(file,key,extra,front=False):
    p=root/'override/ui'/file; src=load(V/file); cur=json.loads(p.read_text())
    name=next(n for n in src if n.split('@')[0]==key)
    el=cur.setdefault(name,json.loads(json.dumps(src[name])))
    el['controls']=extra+el['controls'] if front else el['controls']+extra
    p.write_text(json.dumps(cur,indent=1))
def box(c,size,**more): return {"type":"custom","renderer":"gradient_renderer","color1":c,"color2":c,"size":size,**more}
chat=json.loads((root/'override/ui/chat_screen.json').read_text())
ck=next(k for k in chat if k.split('@')[0]=='chat_screen_content')
chat[ck]['controls']=[c for c in chat[ck]['controls'] if 'gv_who' not in c]
(root/'override/ui/chat_screen.json').write_text(json.dumps(chat,indent=1))
patch('chat_screen.json','chat_screen_content',[{"gv_window":box([0.03,0.04,0.08,0.82],["100% - 4px","100% - 50px"],anchor_from="bottom_left",anchor_to="bottom_left",offset=[2,-27],layer=0,controls=[
    {"gv_top":line(GOLDLINE,["100%",1],"top_left",1)},{"gv_bottom":line(GOLDLINE,["100%",1],"bottom_left",1)},{"gv_side":line(GOLDLINE,[2,"100%"],"top_left",1)}])}],True)
inv=load(V/'inventory_screen.json')
if any(k.split('@')[0]=='recipe_inventory_screen_content' and 'controls' in v for k,v in inv.items() if isinstance(v,dict)):
    patch('inventory_screen.json','recipe_inventory_screen_content',[{"gv_heading":label("INVENTORY","top_left",[10,8],font_scale_factor=2.0)}])
    print('inventory heading added')
(root/'override/theme_textures.txt').unlink(missing_ok=True)
print(painted,'images tinted')

# ---- full-screen layouts for the screens ForceCloseOreUI brings back to JSON
def current(file,key):
    src=load(V/file); p=root/'override/ui'/file
    cur=json.loads(p.read_text()) if p.exists() else {}
    name=next(n for n in src if n.split('@')[0]==key)
    return src['namespace'],name,json.loads(json.dumps(cur.get(name,src[name])))
def put_layout(file,ns,items):
    (L/file).write_text(json.dumps({"namespace":ns,**items},indent=1))
# classic crafting + inventory: your gear on the left, a wide item browser on the right
ns,name,inv=current('inventory_screen.json','recipe_inventory_screen_content')
stack=next(c['content_stack_panel'] for c in inv['controls'] if 'content_stack_panel' in c)
by={next(iter(c)).split('@')[0]:c for c in stack['controls']}
def spacer(w): return {"type":"panel","size":[w,"100%"],"bindings":[{"binding_type":"global","binding_name":"#is_survival_layout","binding_name_override":"#visible"}]}
by['survival_padding']={"survival_padding":spacer("fill")}
stack['size']=["100% - 24px","100% - 64px"]
stack['controls']=[by['survival_padding'],by['player_inventory'],by['center_fold'],by['recipe_book'],{"gv_right_space":spacer("fill")},by['toolbar_anchor']]
inv['controls'].append({"gv_player":label("#playername","top_right",[-10,10],color=[0.96,0.8,0.45],bindings=[{"binding_name":"#playername"}])})
put_layout('inventory_screen.json',ns,{name:inv})
# play: fill the screen like a mission select instead of a small window
ns,name,play=current('play_screen.json','common_play_screen_panel')
play['size']=["100% - 16px","100% - 12px"]
put_layout('play_screen.json',ns,{name:play})
# death: deep red fall-off
ns,name,shade=current('death_screen.json','background_gradient')
shade.update(type="custom",renderer="gradient_renderer",color1=[0.22,0.01,0.02,0.75],color2=[0.02,0.0,0.0,0.95])
put_layout('death_screen.json',ns,{name:shade})
print('layouts:',sorted(p.name for p in L.glob('*.json')))
