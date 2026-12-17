#pragma once
const char albumsHtml[] PROGMEM = R"albums(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Albums · CYD Photo Frame</title>
<style>
*{box-sizing:border-box}body{margin:0 auto;padding:24px;max-width:1060px;background:#11111b;color:#cdd6f4;font:15px/1.5 system-ui,sans-serif}
header,.bar,.entry,.file{display:flex;align-items:center;gap:10px;flex-wrap:wrap}
header{justify-content:space-between;margin-bottom:22px}a{color:#89b4fa;text-decoration:none}
h1,h2,p{margin:0}h1{font-size:26px}h2{font-size:21px;overflow-wrap:anywhere}
main{display:grid;grid-template-columns:30% minmax(0,1fr);gap:16px}
aside,section,dialog{background:#1e1e2e;border:1px solid #313244;border-radius:16px;padding:18px;color:inherit;min-width:0}
section{padding:24px}button,.button,select,input{font:inherit;border:1px solid #45475a;background:#313244;color:inherit;border-radius:9px;padding:9px 13px;max-width:100%}
button,.button,select{cursor:pointer}button:disabled{opacity:.5;cursor:default}
.primary{color:#11111b;background:#cba6f7;border-color:#cba6f7;font-weight:650}
.danger,#error{color:#f38ba8}#error{overflow-wrap:anywhere}#notice{color:#a6e3a1}
small,p{color:#a6adc8}small{display:block;font-size:13px;font-weight:400}
.entry{width:100%;text-align:left;background:none;border-color:transparent;margin-top:5px;flex-wrap:nowrap}
.entry span,.file span{overflow-wrap:anywhere;min-width:0;flex:1}
.entry[aria-current=true]{background:#313244;border-color:#cba6f7}
.entry b{color:#bac2de;font-size:13px}#entries{max-height:62vh;overflow:auto}
.bar{margin:15px 0}.file{border-top:1px solid #45475a;padding:11px 0;cursor:pointer;flex-wrap:nowrap}
input[type=checkbox]{width:19px;height:19px;accent-color:#cba6f7}
#files{max-height:52vh;overflow:auto}.file:hover,.entry:hover{background:#313244}
dialog{width:min(380px,94vw);padding:24px}dialog::backdrop{background:#0009}
form input{display:block;width:100%;margin:4px 0 16px}
[hidden]{display:none!important}
@media(max-width:680px){body{padding:12px}main{display:block}section{margin-top:12px;padding:15px}aside{padding:12px}#entries{max-height:190px}h1{font-size:22px}}
</style></head>
<body><header><a href="/">← CYD Photo Frame</a><h1>Albums</h1></header>
<main><aside><button id="create" class="primary" style="width:100%">+ New album</button><nav id="entries"></nav></aside>
<section>
<h2 id="title">Loading photos…</h2><p id="details"></p>
<div class="bar">
<button class="primary" id="play">Play &amp; restart</button>
<a class="button" id="upload">Upload photos</a>
<button id="edit">Edit</button><button id="remove" class="danger">Delete</button>
</div>
<p id="notice" role="status"></p><p id="error" role="alert"></p>
<div id="tools" class="bar">
<label><input type="checkbox" id="all"> All</label>
<select id="dest" aria-label="Move to album"></select><button id="move" disabled>Move</button>
</div>
<div id="files"></div>
</section></main>
<dialog id="dialog"><form id="form">
<h2 id="heading"></h2>
<label>Album name<input required maxlength="48" id="name" placeholder="Summer holiday"></label>
<label>Album date<input required type="date" id="date" min="0001-01-01" max="9999-12-31"></label>
<p id="problem" role="alert" class="danger"></p>
<div class="bar"><button class="primary">Save</button><button id="cancel" type="button">Cancel</button></div>
</form></dialog>
<script>
const $=id=>document.getElementById(id);
let albums=[], selected='', editing=false, photos=[];
const title=id=>id?id.slice(11):'All photos';
const set=(id,text)=>$(id).textContent=text;
const el=(tag,text)=>{const e=document.createElement(tag);e.textContent=text;return e};
const checked=()=>Array.from($('files').querySelectorAll('input:checked'));
function sync(){
 const n=checked().length;
 $('move').disabled=!n||!$('dest').value;
 $('all').checked=n>0&&n===photos.length;
 $('all').indeterminate=n>0&&n<photos.length;
 set('move',n?'Move ('+n+')':'Move');
}
function render(){
 $('entries').replaceChildren();$('dest').replaceChildren(new Option('Move to…',''));
 $('dest').add(new Option('SD root','/'));
 photos=[];
 for(const a of albums){
   const b=el('button','');b.className='entry';b.setAttribute('aria-current',a.id===selected);
   const name=el('span',title(a.id));
   name.append(el('small',[a.id.slice(0,10),a.active?'On frame':''].filter(Boolean).join(' · ')));
   b.append(name,el('b',a.id?a.photos.length:albums.reduce((n,x)=>n+x.photos.length,0)));
   b.onclick=()=>{selected=a.id;render()};$('entries').append(b);
   if(a.id&&a.id!==selected)$('dest').add(new Option(title(a.id)+' · '+a.id.slice(0,10),a.id));
   if(!selected||selected===a.id)for(const file of a.photos)photos.push({album:a.id,file});
 }
 set('title',title(selected));
 set('details',(selected?selected.slice(0,10)+' · ':'')+photos.length+' photos'+(!selected?' · Uploads go to the SD root':''));
 $('upload').href='/upload?album='+encodeURIComponent(selected);
 $('edit').hidden=$('remove').hidden=!selected;
 $('remove').disabled=photos.length>0;
 $('tools').hidden=!photos.length;
 $('files').replaceChildren();
 if(!photos.length)$('files').append(el('p','No photos yet. Upload JPEG files or move them here from All photos.'));
 photos.forEach(({album,file},i)=>{
   const label=el('label','');label.className='file';
   const check=el('input','');check.type='checkbox';check.value=i;check.onchange=sync;
   const name=el('span',file);if(!selected)name.append(el('small',album||'SD root'));
   label.append(check,name);$('files').append(label);
 });
 sync();
}
async function request(body){
 const r=await fetch('/api/albums',body?{method:'POST',body:new URLSearchParams(body)}:{cache:'no-store'});
 if(!r.ok)throw Error(await r.text());
 if(!body)return await r.json();
}
async function reload(id){
 albums=await request();
 selected=id===undefined?albums.find(a=>a.active)?.id||'':albums.some(a=>a.id===id)?id:'';
 render();
}
async function task(fn){
 set('error','');set('notice','');document.querySelector('main').inert=true;
 try{await fn()}catch(e){set('error',e.message)}finally{document.querySelector('main').inert=false}
}
function editor(edit){
 editing=edit;set('problem','');set('heading',edit?'Edit album':'New album');
 $('name').value=edit?title(selected):'';
 const d=new Date();d.setMinutes(d.getMinutes()-d.getTimezoneOffset());
 $('date').value=edit?selected.slice(0,10):d.toISOString().slice(0,10);
 $('dialog').showModal();
}
$('create').onclick=()=>editor(false);$('edit').onclick=()=>editor(true);
$('cancel').onclick=()=>$('dialog').close();
$('form').onsubmit=async e=>{
 e.preventDefault();const target=$('date').value+' '+$('name').value.trim();
 if(editing&&target===selected)return $('dialog').close();
 $('form').inert=true;
 try{
   await request({op:editing?'rename':'create',album:selected,target});
   $('dialog').close();await task(()=>reload(target));
   set('notice','Album saved. Use Play & restart to refresh the frame.');
 }catch(err){set('problem',err.message)}finally{$('form').inert=false}
};
$('remove').onclick=()=>task(async()=>{
 if(!selected||!confirm('Delete empty album '+selected+'?'))return;
 await request({op:'delete',album:selected});await reload('');
 set('notice','Album removed. Play & restart to refresh the frame.');
});
$('all').onchange=()=>{for(const box of $('files').querySelectorAll('input'))box.checked=$('all').checked;sync()};
$('dest').onchange=sync;
$('move').onclick=()=>task(async()=>{
 const target=$('dest').value==='/'?'':$('dest').value;
 const items=checked().map(c=>photos[c.value]).filter(p=>p.album!==target);
 if(!items.length)throw Error('Choose a different destination.');
 let moved=0;
 try{for(const p of items){await request({op:'move',...p,target});moved++}}
 finally{await reload(selected);set('notice',moved+' moved. Play & restart to refresh the frame.')}
});
$('play').onclick=()=>task(async()=>{
 if(!confirm('Restart the frame and play '+title(selected)+'?'))return;
 await request({op:'play',album:selected});set('notice','Restarting the frame…');
 setTimeout(()=>location.reload(),7000);
});
task(()=>reload());
</script></body></html>)albums";
