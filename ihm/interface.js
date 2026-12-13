
const $=id=>document.getElementById(id),set=(id,v)=>$(id).textContent=v;
document.querySelectorAll('nav button').forEach((b,i)=>b.onclick=()=>{document.querySelector('.sel').className='';b.className='sel';document.querySelectorAll('section').forEach((a,j)=>a.hidden=i!==j)});
async function agir(a){try{let r=await fetch('/acao?a='+a,{method:'POST'});set('msg',await r.text())}catch{set('msg','Sem confirmação HTTP')}}
function render(d){
 let on=!!d.link,s=d.estado,na='Indisponível';
 set('link',on?'● ESP32 ativa':d.raw?'Controle sem dados atuais':'IHM desconectada');$('link').className=on?'ok':'bad';
 $('frame').className='frame '+(!on?'unknown':s&1?'open':'');
 set('pos',!on?na:s&1?'Aberta':'Fechada');
 $('open').disabled=$('close').disabled=!on || d.acao===1;
 set('luz',!on||s&64?na:s&2?'ON':'OFF');
 set('gas',!on||s&32?na:s&4?'ACIONADO':'NORMAL');
 set('obs',!on?na:s&8?'OBSTÁCULO DETECTADO':'PASSAGEM LIVRE');
 set('atuacao',!on?'Sem confirmação':d.pwm?(s&1?'PWM aplicado para abrir':'PWM aplicado para fechar'):'PWM não aplicado');
 set('chuva',!on?na:s&16?'CHUVA DETECTADA':'SEM CHUVA');
 set('p27',on && (d.raw[3]&8)?(s&16?'LOW · pressionado':'HIGH · solto'):na);
 set('nota',!on?'Estados indisponíveis ou desatualizados.':(s&36 || d.motivo===3 || d.motivo===4)?(s&16?'Chuva · fechamento suspenso por proteção.':'Fechamento bloqueado por proteção.'):(s&16?'Fechamento automático por chuva. Abertura manual bloqueada.':''));
 set('manual',on && d.acao?'Último pedido · '+d.manual+' · '+['','Aguardando resposta','Pedido bloqueado','Autorizado, PWM aplicado','Autorizado, falha no PWM','Sem confirmação'][d.acao]:'');
 ['ldr','pot'].forEach((id,i)=>set(id,d.raw && d.raw[3]&(1<<i)?d.raw[i]:na));
 set('botao',d.raw && (d.raw[3]&4)?(d.raw[2]?'LOW · pressionado':'HIGH · solto'):na);
 set('diag',!on?na:'Ciclo #'+d.seq+' · '+d.idade+' ms atrás · '+d.us+' µs até a saída. Faixa das 16 amostras · LDR '+(d.raw[3]&1?d.raw[4]+'–'+d.raw[5]:na)+' · Gás '+(d.raw[3]&2?d.raw[6]+'–'+d.raw[7]:na));
 $('start').disabled=!on||!!d.teste;$('stop').disabled=!d.teste;$('csv').hidden=!d.raw||!!d.teste;
 set('cont',d.raw?(d.teste?'Gravando #'+d.teste:'Parado')+' · Recebidos '+d.total+' · Sobrescritos '+d.desc+' · Descartados '+d.faltam:na);
 $('hist').innerHTML=(d.hist||[]).map(r=>'<tr>'+r.slice(0,4).map(v=>'<td>'+v+'</td>').join('')+'</tr>').join('');
}
async function atualizar(){let c=new AbortController(),t=setTimeout(()=>c.abort(),900);try{let r=await fetch('/dados',{signal:c.signal,cache:'no-store'});render(await r.json())}catch{render({})}finally{clearTimeout(t);setTimeout(atualizar,300)}}atualizar();
