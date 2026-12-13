#include <Arduino.h>
#include "credenciais.h"
#include <WiFi.h>
#include <WebServer.h>
#include <esp_adc/adc_oneshot.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

// BCC722 • ESP32 Dev Module • Arduino-ESP32 3.3.12
constexpr int BOTAO=26, BOTAO_CHUVA=27, SERVO=25, AMARELO=18, AZUL=21, VERMELHO=23;
constexpr bool LEDS_FISICOS=true;
constexpr int FECHADA_US=1000, ABERTA_US=2000, GAS_MAX=2048, LIMIAR_LDR=1800;
constexpr bool ESCURO_BAIXO=true;
constexpr unsigned CAP=1200, PRAZO_US=20000;
enum { ABERTA=1, LUZ=2, ALARME=4, OBSTACULO=8, CHUVA=16, GAS_RUIM=32, LDR_RUIM=64 };
enum { ABRIR=1, FECHAR=2 };
// Dois contatos independentes para GND. Uma transição não reinicia o tempo do outro.
struct Contato {
    bool candidato=false, ativo=false, pronto=false;
    uint32_t desde=0;
    void iniciar(int pino){
        candidato=digitalRead(pino)==LOW;
        desde=millis();
    }
    bool atualizar(int pino,uint32_t agora){
        bool baixo=digitalRead(pino)==LOW;
        if(baixo!=candidato){candidato=baixo;desde=agora;}
        if(agora-desde<20 || (pronto && candidato==ativo))return false;
        pronto=true;ativo=candidato;
        return true;
    }
};
struct Medida {uint16_t media,minimo,maximo;};
struct Evento {
    uint32_t id,ms,inicio,decisao,emissao,ensaio;
    Medida ldr,gas;
    uint8_t validos,botao,anterior,estado,pedido,resultado,motivo,tarefa,prioridade;
    bool pwm;
};
struct Dados {
    Evento atual;
    uint32_t ensaio,total,descartes,tempoPedido;
    uint8_t ordem,manual,acaoManual,razao;
    bool temSensor;
};
WebServer http(80);
portMUX_TYPE trava=portMUX_INITIALIZER_UNLOCKED;
Dados dados={};
Evento historico[CAP];
uint32_t token=0;
enum { QGAS, QANTI, QLUZ, QJANELA, QLOG };
QueueHandle_t fila[5];
const char *tarefas[]={"","Gas","Antiesmagamento","Janela","Iluminacao"};
const char *pedidos[]={"nenhum","abrir","fechar"};
const char *resultados[]={"automatico","autorizado","bloqueado"};
const char *motivos[]={"nenhum","gas","ADC_gas_invalido","obstaculo","botao_em_transicao","chuva"};
Dados ler(){
    portENTER_CRITICAL(&trava);
    Dados d=dados;
    portEXIT_CRITICAL(&trava);
    return d;
}
bool online(const Dados &d){return d.temSensor && millis()-d.atual.ms<400;}
bool medir(adc_oneshot_unit_handle_t adc,adc_channel_t ch,Medida &m){
    uint32_t soma=0;
    m.minimo=4095;m.maximo=0;
    for(int k=0;k<16;k++){
        int a;
        if(adc_oneshot_read(adc,ch,&a)!=ESP_OK || a<0 || a>4095)return false;
        if(a<m.minimo)m.minimo=a;
        if(a>m.maximo)m.maximo=a;
        soma+=a;
    }
    m.media=(soma+8)/16;
    return true;
}
void aquisicao(void*){
    adc_oneshot_unit_handle_t adc=nullptr;
    adc_oneshot_unit_init_cfg_t cfg={};
    cfg.unit_id=ADC_UNIT_1;
    adc_oneshot_chan_cfg_t canal={};
    canal.atten=ADC_ATTEN_DB_12;canal.bitwidth=ADC_BITWIDTH_12;
    bool ok=adc_oneshot_new_unit(&cfg,&adc)==ESP_OK;
    bool l=ok && adc_oneshot_config_channel(adc,ADC_CHANNEL_6,&canal)==ESP_OK; // GPIO34
    bool g=ok && adc_oneshot_config_channel(adc,ADC_CHANNEL_4,&canal)==ESP_OK; // GPIO32
    Contato obstaculo,chuva;
    obstaculo.iniciar(BOTAO);
    chuva.iniciar(BOTAO_CHUVA);
    uint32_t publicado=0,id=0;
    TickType_t tick=xTaskGetTickCount();
    for(;;){
        vTaskDelayUntil(&tick,pdMS_TO_TICKS(5));
        uint32_t t=millis();
        bool mudou=obstaculo.atualizar(BOTAO,t);
        mudou|=chuva.atualizar(BOTAO_CHUVA,t);
        if(!obstaculo.pronto || !chuva.pronto)continue;
        portENTER_CRITICAL(&trava);
        uint8_t pedido=dados.ordem;
        if(pedido && millis()-dados.tempoPedido>300){dados.acaoManual=5;pedido=0;}
        dados.ordem=0;
        uint32_t ensaio=dados.ensaio;
        portEXIT_CRITICAL(&trava);
        if(!mudou && !pedido && t-publicado<100)continue;
        publicado=t;
        Evento v={};
        v.inicio=micros();v.ms=t;v.id=++id;v.ensaio=ensaio;
        v.pedido=pedido;v.botao=obstaculo.ativo;v.validos=12;
        if(chuva.ativo)v.estado|=CHUVA;
        if(l && medir(adc,ADC_CHANNEL_6,v.ldr))v.validos|=1;
        if(g && medir(adc,ADC_CHANNEL_4,v.gas))v.validos|=2;
        xQueueSend(fila[QGAS],&v,portMAX_DELAY);
    }
}
void gas(void*){
    Evento v;
    for(;;){
        xQueueReceive(fila[QGAS],&v,portMAX_DELAY);
        if(!(v.validos&2))v.estado|=GAS_RUIM;
        else if(v.gas.media>GAS_MAX)v.estado|=ALARME;
        xQueueSend(fila[QANTI],&v,portMAX_DELAY);
    }
}
void antiesmagamento(void*){
    Evento v;
    for(;;){
        xQueueReceive(fila[QANTI],&v,portMAX_DELAY);
        if(v.botao)v.estado|=OBSTACULO;
        xQueueSend(fila[QLUZ],&v,portMAX_DELAY);
    }
}
void iluminacao(void*){
    Evento v;
    for(;;){
        xQueueReceive(fila[QLUZ],&v,portMAX_DELAY);
        if(!(v.validos&1))v.estado|=LDR_RUIM;
        else if(ESCURO_BAIXO?v.ldr.media<LIMIAR_LDR:v.ldr.media>LIMIAR_LDR)v.estado|=LUZ;
        xQueueSend(fila[QJANELA],&v,portMAX_DELAY);
    }
}
void decidir(Evento &v,uint8_t anterior,bool baixo){
    // Lembra a posição de antes do alarme de gás para voltar a ela depois.
    static bool gasAtivo=false, abertaAntesGas=false;
    static int8_t retorno=-1; // -1 nenhum, 0 fechar, 1 abrir
    v.anterior=anterior;
    // Gás > obstáculo (só impede fechar) > chuva > comando manual > retenção.
    const bool chove=(v.estado&CHUVA)!=0;
    const bool eraAberta=anterior!=255 && (anterior&ABERTA);
    const bool gas=(v.estado&(ALARME|GAS_RUIM))!=0;
    const bool obst=(v.estado&OBSTACULO) || baixo;
    if(gas){
        if(!gasAtivo){gasAtivo=true;abertaAntesGas=eraAberta;}
        if(v.pedido)abertaAntesGas=v.pedido==ABRIR; // pedido durante o gás vale depois
        retorno=-1;
    }else{
        if(gasAtivo){gasAtivo=false;retorno=abertaAntesGas;}
        if(v.pedido)retorno=-1;
    }
    const bool manter=!v.pedido && (retorno>=0?retorno==1:eraAberta);
    bool abrir=gas || (!chove && (v.pedido==ABRIR || manter));
    // Obstáculo só atua quando a janela iria fechar (aberta ou posição desconhecida).
    const bool segura=obst && !abrir && (anterior==255 || eraAberta);
    if(segura)abrir=true;
    v.motivo=(v.estado&ALARME)?1:(v.estado&GAS_RUIM)?2:segura?((v.estado&OBSTACULO)?3:4):chove?5:0;
    bool protecao=v.motivo>=1 && v.motivo<=4;
    if(abrir)v.estado|=ABERTA;
    bool aberta=(v.estado&ABERTA)!=0;
    if(retorno>=0 && aberta==(retorno==1))retorno=-1;
    v.resultado=!v.pedido?0:((v.pedido==ABRIR)==aberta?1:2);
    v.tarefa=protecao?(v.motivo<=2?1:2):(!chove && !v.pedido && (anterior^v.estado)==LUZ?4:3);
    v.prioridade=v.tarefa==1?4:v.tarefa==2?3:2;
}
void janela(void*){
    Evento v;
    uint8_t anterior=255;
    // Apenas esta tarefa escreve no LEDC. O hardware repete o pulso a 50 Hz.
    bool pwm=ledcAttach(SERVO,50,16);
    Serial.printf("[servo] GPIO%d ledcAttach=%d\n",SERVO,int(pwm));
    uint32_t aplicado=0, avisado=0;
    for(;;){
        xQueueReceive(fila[QJANELA],&v,portMAX_DELAY);
        decidir(v,anterior,digitalRead(BOTAO)==LOW);
        v.decisao=micros()-v.inicio;
        if(LEDS_FISICOS){
            digitalWrite(AMARELO,(v.estado&LUZ)?HIGH:LOW);
            digitalWrite(AZUL,(v.estado&ABERTA)?HIGH:LOW);
            digitalWrite(VERMELHO,(v.estado&ALARME)?HIGH:LOW);
        }
        const uint32_t alvo=(v.estado&ABERTA)?ABERTA_US:FECHADA_US;
        // Correção 1: se o LEDC não foi ativado, tenta de novo a cada evento.
        if(!pwm){
            pwm=ledcAttach(SERVO,50,16);
            if(pwm)Serial.printf("[servo] GPIO%d ledcAttach=1 (nova tentativa)\n",SERVO);
        }
        // Correção 2: reescreve o duty em todo evento, como no original,
        // para recuperar o sinal caso uma escrita anterior tenha se perdido.
        aplicado=(pwm && ledcWrite(SERVO,(alvo*65536UL+10000)/20000))?alvo:0;
        // Correção 3: avisa no serial só quando o pulso comandado muda.
        if(aplicado!=avisado){
            avisado=aplicado;
            Serial.printf("[servo] pulso=%lu us estado=%u motivo=%s\n",(unsigned long)aplicado,v.estado,motivos[v.motivo]);
        }
        // Só confirma o alvo do aplicativo quando o pulso corresponde a ele.
        v.pwm=(aplicado==alvo);
        v.emissao=micros()-v.inicio;
        anterior=v.estado;
        portENTER_CRITICAL(&trava);
        dados.temSensor=true;dados.atual=v;
        if(v.pedido){
            dados.razao=v.motivo;
            dados.acaoManual=v.resultado==2?2:(v.pwm?3:4);
        }
        portEXIT_CRITICAL(&trava);
        if(v.ensaio && xQueueSend(fila[QLOG],&v,0)!=pdPASS){
            portENTER_CRITICAL(&trava);
            if(dados.ensaio==v.ensaio)dados.descartes++;
            portEXIT_CRITICAL(&trava);
        }
    }
}
void registro(void*){
    Evento v;
    for(;;){
        xQueueReceive(fila[QLOG],&v,portMAX_DELAY);
        portENTER_CRITICAL(&trava);
        if(v.ensaio==dados.ensaio)historico[dados.total++%CAP]=v;
        portEXIT_CRITICAL(&trava);
    }
}

const char PAGINA[] PROGMEM=R"HTML(<!doctype html><html lang="pt-BR"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Automação residencial • BCC722</title><style>
*{box-sizing:border-box}body{margin:auto;padding:24px 16px;max-width:850px;background:#eff3f3;color:#143337;font:16px system-ui}header,nav,.row{display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap}small,label{font-size:12px;letter-spacing:1.3px;font-weight:700;text-transform:uppercase}h1{margin:4px 0;letter-spacing:-1px;font-size:27px}nav{margin:20px 0;gap:3px}button,a{border:none;border-radius:14px;padding:16px;background:#11665e;color:white;font:600 17px system-ui;cursor:pointer;text-decoration:none;flex:1;text-align:center}nav button{padding:12px 4px;background:transparent;color:#476367;font-size:14px}nav .sel,article{background:white;box-shadow:0 4px 14px #18343709}article{border-radius:22px;padding:20px;margin:12px 0}button:disabled{opacity:.42;cursor:default}#link{border-radius:24px;background:#fff;padding:10px;font-size:14px}.ok{color:#007561}.bad{color:#aa391f}.hero{background:#103d42;color:#fff;display:flex;align-items:center;justify-content:space-evenly;gap:12px;padding:26px 16px}.hero b{display:block;font-size:clamp(20px,4vw,34px);margin-top:6px}.hero small{color:#a2dacf}.frame{width:40%;max-width:200px;aspect-ratio:1.3;background:linear-gradient(155deg,#85cdde 48%,#7bb69b 48% 70%,#368672 70%);border:7px solid #fff;border-radius:4px;position:relative;perspective:380px}.frame:after{content:'';position:absolute;left:-10%;bottom:-14px;width:120%;height:7px;background:#c4d9d8;border-radius:5px}.frame i{position:absolute;inset:0;border:5px solid #d1e7ea;background:linear-gradient(135deg,#e6ffff44 35%,#fff7 35% 45%,#e6ffff44 45%);transform-origin:left}.open i{transform:rotateY(65deg)}.unknown{visibility:hidden}.tiles{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:9px}.tiles article{margin:6px 0}.tiles b{display:block;margin-top:12px}#close{background:#344e5f}p{line-height:1.55;font-size:14px}table{width:100%;font-size:13px;text-align:left;border-collapse:collapse}td,th{padding:9px 3px;border-bottom:1px solid #ddd}article{overflow:auto}.hero{overflow:visible}h2{font-size:20px}
</style>
<header><div><small>BCC722 &nbsp; / &nbsp; ESP32 · FreeRTOS</small><h1>Automação residencial</h1></div><strong id="link">Sem dados</strong></header>
<nav><button class="sel">Controle</button><button>Diagnóstico</button><button>Histórico</button></nav>
<section><article class="hero"><div><small>Posição comandada</small><b id="pos">Indisponível</b></div><div id="frame" class="frame unknown"><i></i></div></article>
<div class="row"><button disabled id="open" onclick="agir('abrir')">↗ Abrir</button><button disabled id="close" onclick="agir('fechar')">↙ Fechar</button></div>
<article><small>Acionamento da janela</small><h2 id="atuacao">Sem confirmação</h2><p id="manual"></p><small>Movimento físico sem sensor de posição</small></article><p id="nota"></p><div class="tiles"><article>Iluminação<b id="luz">—</b></article><article>Alarme de gás<b id="gas">—</b></article><article>Obstáculo<b id="obs">—</b></article><article>Chuva<b id="chuva">—</b></article></div></section>
<section hidden><article><h2>Aquisição local · ESP32</h2><div class="tiles"><div>LDR · média ADC<b id="ldr"></b></div><div>Gás · média ADC<b id="pot"></b></div><div>Obstáculo · GPIO26<b id="botao"></b></div><div>Chuva · GPIO27<b id="p27"></b></div></div><p id="diag"></p></article></section>
<section hidden><article><h2>Ensaio experimental</h2><p>Memória volátil • últimos 1.200 registros. Iniciar apaga o ensaio anterior. Encerre e exporte antes de desligar.</p><div class="row"><button id="start" disabled onclick="agir('inicio')">Iniciar</button><button id="stop" disabled onclick="agir('fim')">Encerrar</button><a id="csv" hidden href="/csv">Baixar CSV</a></div><p id="cont"></p><table><thead><tr><th>ID</th><th>ESP32 ms</th><th>Tarefa</th><th>Ciclo µs</th></tr></thead><tbody id="hist"></tbody></table><p>Últimos 8 eventos. Prazo de processamento de 20 ms. Sem medição do deslocamento físico.</p></article></section>
<p id="msg" role="status"></p>
<script>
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
</script></html>)HTML";
Evento registroEm(uint32_t pos){
    portENTER_CRITICAL(&trava);
    Evento v=historico[pos%CAP];
    portEXIT_CRITICAL(&trava);
    return v;
}
String campo(int valor,bool ok){return ok?String(valor):String("");}
void csv(){
    Dados d=ler();
    if(d.ensaio){http.send(409,"text/plain","Encerre o ensaio");return;}
    http.sendHeader("Content-Disposition","attachment; filename=janela_esp32.csv");
    http.setContentLength(CONTENT_LENGTH_UNKNOWN);
    http.send(200,"text/csv; charset=utf-8","");
    http.sendContent("ensaio;evento;esp_ms;ldr_adc;gas_adc;botao_pressionado;evento_obstaculo;validos;tarefa;prioridade;antes;depois;pedido;resultado;protecao;posicao_comandada;pwm_aplicado;inicio_decisao_us;decisao_saida_us;inicio_saida_us;prazo_us;violou;descartados;sobrescritos;ldr_min;ldr_max;gas_min;gas_max;chuva_ativa;evento_chuva\r\n");
    unsigned perdidos=d.total>CAP?d.total-CAP:0;
    for(unsigned k=perdidos;k<d.total;k++){
        Evento v=registroEm(k);
        String s;s.reserve(275);
        s+=String(v.ensaio)+";"+v.id+";"+v.ms+";"+campo(v.ldr.media,v.validos&1)+";"+campo(v.gas.media,v.validos&2)+";"+v.botao+";";
        if(v.anterior!=255 && ((v.anterior^v.estado)&OBSTACULO))s+=v.botao?"DETECCAO":"LIBERACAO";
        s+=String(";")+v.validos+";"+tarefas[v.tarefa]+";"+v.prioridade+";"+campo(v.anterior,v.anterior!=255)+";"+v.estado+";";
        s+=String(pedidos[v.pedido])+";"+resultados[v.resultado]+";"+motivos[v.motivo]+";"+((v.estado&ABERTA)?"aberta":"fechada")+";"+int(v.pwm)+";";
        s+=String(v.decisao)+";"+(v.emissao-v.decisao)+";"+v.emissao+";"+PRAZO_US+";"+int(v.emissao>PRAZO_US)+";"+d.descartes+";"+perdidos+";";
        s+=campo(v.ldr.minimo,v.validos&1)+";"+campo(v.ldr.maximo,v.validos&1)+";"+campo(v.gas.minimo,v.validos&2)+";"+campo(v.gas.maximo,v.validos&2)+";";
        s+=(v.estado&CHUVA)?"1;":"0;";
        if(v.anterior!=255 && ((v.anterior^v.estado)&CHUVA))
            s+=(v.estado&CHUVA)?"INICIO":"FIM";
        s+="\r\n";
        http.sendContent(s);
    }
    http.sendContent("");
}
void statusJson(){
    Dados d=ler();
    Evento v=d.atual;
    bool ativo=online(d);
    String s;s.reserve(1000);
    s=String("{\"link\":")+int(ativo)+",\"idade\":"+(millis()-v.ms)+",\"estado\":"+v.estado+",\"motivo\":"+v.motivo+",\"seq\":"+v.id+",\"pwm\":"+int(v.pwm);
    s+=String(",\"raw\":[")+v.ldr.media+","+v.gas.media+","+v.botao+","+(ativo?int(v.validos):0)+","+v.ldr.minimo+","+v.ldr.maximo+","+v.gas.minimo+","+v.gas.maximo+"]";
    s+=String(",\"us\":")+v.emissao+",\"teste\":"+d.ensaio+",\"total\":"+d.total+",\"desc\":"+(d.total>CAP?d.total-CAP:0)+",\"faltam\":"+d.descartes;
    s+=String(",\"manual\":\"")+pedidos[d.manual]+(d.acaoManual==2?String(" / ")+motivos[d.razao]:String(""))+"\",\"acao\":"+d.acaoManual+",\"hist\":[";
    for(unsigned k=0;k<8 && k<d.total;k++){
        Evento item=registroEm(d.total-1-k);
        if(k)s+=",";
        s+=String("[")+item.id+","+item.ms+",\""+tarefas[item.tarefa]+"\","+item.emissao+"]";
    }
    http.send(200,"application/json",s+"]}");
}
bool autorizado(){
    http.sendHeader("Cache-Control","no-store");
    if(http.authenticate(IHM_USUARIO,IHM_SENHA))return true;
    http.requestAuthentication();return false;
}
void acaoWeb(){
    if(!autorizado())return;
    String a=http.arg("a");
    Dados d=ler();
    int codigo=200;
    if(a=="inicio" && !d.ensaio && online(d)){
        if(!++token)token=1;
        portENTER_CRITICAL(&trava);
        dados.descartes=dados.total=0;dados.ensaio=token;
        portEXIT_CRITICAL(&trava);
    }else if(a=="fim"){
        portENTER_CRITICAL(&trava);
        dados.ensaio=0;
        portEXIT_CRITICAL(&trava);
    }else if((a=="abrir" || a=="fechar") && online(d)){
        uint8_t ordem=a=="abrir"?ABRIR:FECHAR;
        uint32_t agora=millis();
        portENTER_CRITICAL(&trava);
        if(dados.acaoManual==1)codigo=409;
        else {dados.tempoPedido=agora;dados.manual=dados.ordem=ordem;dados.acaoManual=1;}
        portEXIT_CRITICAL(&trava);
    }else codigo=409;
    http.send(codigo,"text/plain",codigo==200?"Solicitação recebida":"Indisponível ou ocupado");
}
void falha(){
    Serial.println("Falha ao iniciar FreeRTOS");
    for(;;)delay(1000);
}
void setup(){
    Serial.begin(115200);
    pinMode(BOTAO,INPUT_PULLUP);
    pinMode(BOTAO_CHUVA,INPUT_PULLUP);
    if(LEDS_FISICOS){
        pinMode(AMARELO,OUTPUT);pinMode(AZUL,OUTPUT);pinMode(VERMELHO,OUTPUT);
        digitalWrite(AMARELO,LOW);digitalWrite(AZUL,LOW);digitalWrite(VERMELHO,LOW);
    }
    for(int q=0;q<5;q++){
        fila[q]=xQueueCreate(q==QLOG?12:2,sizeof(Evento));
        if(!fila[q])falha();
    }
    if(xTaskCreatePinnedToCore(registro,"Registro",3072,nullptr,1,nullptr,1)!=pdPASS ||
       xTaskCreatePinnedToCore(janela,"Janela",4096,nullptr,2,nullptr,1)!=pdPASS ||
       xTaskCreatePinnedToCore(iluminacao,"Luz",3072,nullptr,2,nullptr,1)!=pdPASS ||
       xTaskCreatePinnedToCore(antiesmagamento,"Antiesmaga",3072,nullptr,3,nullptr,1)!=pdPASS ||
       xTaskCreatePinnedToCore(gas,"Gas",3072,nullptr,4,nullptr,1)!=pdPASS ||
       xTaskCreatePinnedToCore(aquisicao,"Sensores",4096,nullptr,5,nullptr,1)!=pdPASS)falha();
    WiFi.mode(WIFI_AP);
    IPAddress ip(192,168,4,1);
    WiFi.softAPConfig(ip,ip,IPAddress(255,255,255,0));
    if(!WiFi.softAP(REDE_NOME,REDE_SENHA))Serial.println("Falha no AP");
    http.on("/",HTTP_GET,[]{if(autorizado())http.send_P(200,"text/html; charset=utf-8",PAGINA);});
    http.on("/dados",HTTP_GET,[]{if(autorizado())statusJson();});
    http.on("/acao",HTTP_POST,acaoWeb);
    http.on("/csv",HTTP_GET,[]{if(autorizado())csv();});
    http.begin();
}
void loop(){
    http.handleClient();
    static uint32_t ultimo=0;
    if(millis()-ultimo>=500){
        ultimo=millis();
        Dados d=ler();Evento v=d.atual;
        Serial.printf("id=%lu validos=%u LDR=%u[%u..%u] gas=%u[%u..%u] botao=%u chuva=%u estado=%u PWM=%d us=%lu\n",
          (unsigned long)v.id,v.validos,v.ldr.media,v.ldr.minimo,v.ldr.maximo,v.gas.media,v.gas.minimo,v.gas.maximo,v.botao,unsigned((v.estado&CHUVA)!=0),v.estado,v.pwm,(unsigned long)v.emissao);
    }
    delay(2);
}
