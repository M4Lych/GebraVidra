// Gacha gratis: hadiahnya warna aksen menu. Tidak ada pembelian.
const PRIZES=[['Biasa','#4aa3ff',60],['Langka','#b06bff',30],['Epik','#ff5ab0',8],['Legenda','#ffbe5a',2]];
const st=Object.assign({pulls:0,accent:'#4aa3ff'},window.DLC_STORE);
const paint=()=>{const s=document.querySelector('#gstyle')||document.head.appendChild(Object.assign(document.createElement('style'),{id:'gstyle'}));
s.textContent=`nav button.on,#list div.on{border-color:${st.accent}!important}`};
const btn=el('button','Gacha',document.querySelector('#foot'));btn.id='gacha';
btn.onclick=()=>{let r=Math.random()*100;const p=PRIZES.find(x=>(r-=x[2])<0)||PRIZES[0];
st.pulls++;st.accent=p[1];paint();send('store:'+JSON.stringify(st));
const c=panel(p[0]+'!','Tarikan ke-'+st.pulls,'GACHA');action(c,'Tutup',unselect)};
paint();
