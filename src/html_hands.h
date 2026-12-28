#pragma once
// What Orbit does in a page that is on the screen, written for the browser: a piece of it is pointed at, a text is changed where
// it is. It leaves nothing in the page but one name, __orbit2, and what it says goes to html.cpp, that trusts it with little.

namespace orbit {

// With the color of the repository, "111,168,224". No other percent sign is in it.
constexpr char k_hands[] = R"js((()=>{const C='%s',W=/[^ \t\n\r\f]/;
const say=m=>chrome.webview.postMessage(Object.assign(m,{page:location.href}));
const flat=s=>[...s.replace(/[ \t\n\r\f]+/g,' ').replace(/^ | $/g,'')].slice(0,160).join('');
const attr=(e,n)=>e.getAttribute(n)||'';
const about=e=>{const i=attr(e,'id'),c=attr(e,'class'),all=[...document.getElementsByTagName(e.localName)].filter(o=>attr(o,'id')===i&&attr(o,'class')===c);
return{name:e.localName,id:i,classes:c,nth:all.indexOf(e),of:all.length,words:flat(e.textContent)}};
const stop=v=>{v.preventDefault();v.stopImmediatePropagation()};

let aim=false,at=null,menu=null,quiet=0,host,box,tag;
const under=v=>{const e=document.elementFromPoint(v.clientX,v.clientY);return e&&e!==document.documentElement?e:document.body};
const show=e=>{if(!host){host=document.createElement('orbit2-frame');host.style.cssText='all:initial;position:fixed;inset:0;pointer-events:none;z-index:2147483647';
const r=host.attachShadow({mode:'closed'});box=document.createElement('div');tag=document.createElement('div');r.append(box,tag);
box.style.cssText=`position:fixed;outline:2px solid rgb(${C});background:rgba(${C},.14)`;
tag.style.cssText=`position:fixed;font:12px/20px Cascadia Mono,Consolas,monospace;background:rgb(${C});color:#0b1118;padding:0 7px;white-space:nowrap`}
if(!host.isConnected){host.style.zoom=1/(document.documentElement.currentCSSZoom||1);document.documentElement.append(host)}
const r=e.getBoundingClientRect();Object.assign(box.style,{left:r.left+'px',top:r.top+'px',width:r.width+'px',height:r.height+'px'});
tag.textContent=e.localName+(e.id?'#'+e.id:'')+[...e.classList].slice(0,2).map(x=>'.'+x).join('');
Object.assign(tag.style,{left:Math.max(0,r.left-2)+'px',top:(r.top>=22?r.top-22:Math.max(0,Math.min(r.bottom+2,innerHeight-20)))+'px'})};
const pick=e=>{const l=[];for(let o=e;o&&l.length<8;o=o.parentElement)l.push(about(o));say({pick:l})};
const point=on=>{aim=on;at=null;document.documentElement.style.cursor=on?'crosshair':'';if(!on&&host)host.remove()};
for(const n of['pointerdown','mousedown','pointerup','mouseup','click','dblclick'])addEventListener(n,v=>{if(!aim)return;stop(v);
if(n==='click'&&v.isTrusted){const e=under(v);point(false);quiet=Date.now()+600;pick(e)}},true);
addEventListener('mousemove',v=>{if(aim)show(at=under(v))},true);
addEventListener('scroll',()=>{if(aim&&at)show(at)},true);
addEventListener('contextmenu',v=>{menu=v.target.nodeType===1?v.target:v.target.parentElement},true);

let ask=null,now=null;
const own=e=>[...e.childNodes].filter(n=>n.nodeType===3&&W.test(n.data));
addEventListener('dblclick',v=>{if(aim||now||!v.isTrusted||Date.now()<quiet)return;
const r=document.caretRangeFromPoint(v.clientX,v.clientY),t=r&&r.startContainer,e=t&&t.parentElement,s=getSelection();
if(!e||t.nodeType!==3||t.data.length>6000||!(e instanceof HTMLElement)||e.isContentEditable||e.closest('button,select,textarea,input'))return;
const nth=own(e).indexOf(t),mine=s.anchorNode===t&&s.focusNode===t;if(nth<0)return;
ask={t,e,nth,from:mine?Math.min(s.anchorOffset,s.focusOffset):r.startOffset,to:mine?Math.max(s.anchorOffset,s.focusOffset):r.startOffset};
say({may:[about(e)],nth,was:t.data})});
const edit=()=>{const a=ask;ask=null;if(!a||now||!a.t.isConnected)return;const what=about(a.e),was=a.t.data;
const head=/^[ \t\n\r\f]*/.exec(was)[0].length,past=was.length-/[ \t\n\r\f]*$/.exec(was)[0].length;
const core=a.t.splitText(head),tail=core.splitText(past-head),w=document.createElement('orbit2-text'),len=past-head;
core.replaceWith(w);w.append(core);w.contentEditable='plaintext-only';w.spellcheck=false;
w.style.cssText=`outline:2px solid rgb(${C});outline-offset:3px;user-select:text;cursor:text`;
now={t:a.t,w,tail,what,nth:a.nth,was,head:was.slice(0,head),end:was.slice(past)};w.addEventListener('blur',()=>done(true));w.focus();
const in_it=n=>Math.max(0,Math.min(len,n-head));getSelection().setBaseAndExtent(core,in_it(a.from),core,in_it(a.to));say({editing:true})};
const done=keep=>{if(!now)return;const x=now;now=null;const l=[...x.w.childNodes];
const text=x.head+l.map((n,i)=>n.nodeName==='BR'?(i+1<l.length?' ':''):n.textContent).join('')+x.end,is=keep?text:x.was;
x.t.data=is;x.w.remove();x.tail.remove();say({editing:false});if(is!==x.was)say({write:[x.what],nth:x.nth,was:x.was,now:is})};

addEventListener('keydown',v=>{if(now){if(v.key==='Enter'&&!v.isComposing){stop(v);done(true)}else if(v.key==='Escape'){stop(v);done(false)}else v.stopImmediatePropagation();return}
if(aim&&v.key==='Escape'){stop(v);point(false);say({aimed:true});return}
const k=v.key.toLowerCase(),e=v.target;if(!v.ctrlKey||v.altKey||v.shiftKey||(k!=='z'&&k!=='y')||e.isContentEditable||/^(INPUT|TEXTAREA)$/.test(e.nodeName))return;
stop(v);say({step:k==='z'?-1:1})},true);
for(const n of['keyup','keypress'])addEventListener(n,v=>{if(now)v.stopImmediatePropagation()},true);
window.__orbit2={point,edit,menu:()=>{if(menu&&menu.isConnected)pick(menu)}}})();)js";

} // namespace orbit
