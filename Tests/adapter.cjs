const a=require('avr8js'),fs=require('fs'),eq=require('assert/strict').deepEqual;
const image=fs.readFileSync('work/app.bin');
function board(mode=2,program=image,initial="",cold=false){
  const flash=new Uint16Array(16384);
  new Uint8Array(flash.buffer).set(program);
  const cpu=new a.CPU(flash,2048), mem=cpu.data;
  const [b,c,d]=[a.portBConfig,a.portCConfig,a.portDConfig].map(p=>new a.AVRIOPort(cpu,p));
  const ee=new a.EEPROMMemoryBackend(1024);
  ee.memory[0]=mode;
  new a.AVREEPROM(cpu,ee);
  new a.AVRTimer(cpu,a.timer0Config);
  new a.AVRTimer(cpu,a.timer1Config);
  let high=false, phase=0, keys=initial;
  function pad(s=keys){
    keys=s;
    if(keys==='none'){
      for(const pin of [0,1,2,7]) b.setPin(pin,true);
      for(const pin of [6,7]) d.setPin(pin,true);
      return;
    }
    const k=x=>keys.includes(x);
    const ext=phase===6, low=phase%2;
    b.setPin(0,ext?!k('X'):phase===7||(!low&&!k('L')));
    b.setPin(1,ext?!k('M'):phase===7||(!low&&!k('R')));
    d.setPin(6,ext?!k('Z'):phase===7||(phase!==5&&!k('U')));
    d.setPin(7,ext?!k('Y'):phase===7||(phase!==5&&!k('D')));
    b.setPin(2,!k(low?'S':'C'));
    b.setPin(7,!k(low?'A':'B'));
  }
  pad();
  d.addListener((v,old)=>{
    if(!((v^old)&32))return;
    if((old&32)||phase)phase=(phase+1)%8;
    pad();
  });
  function us(t){
    const end=cpu.cycles+Math.round(t*8);
    while(cpu.cycles<end){a.avrInstruction(cpu);cpu.tick();}
  }
  function edge(){high=!high;d.setPin(0,high);}
  function read(){
    const x=mem[0x28],y=mem[0x2b];
    return ((x>>5)&1)|((x>>3)&2)|((x>>1)&4)|((x<<1)&8)|((y<<3)&48);
  }
  function packet(n=8,delay=25){
    const p=[];
    for(let i=0;i<n;i++){edge();us(delay);p.push(read());us(50-delay);}
    return p;
  }
  if(!cold)us(program===image?2052000:2000);
  function untilPC(word){
    const deadline=cpu.cycles+40000;
    while(cpu.pc!==word && cpu.cycles<deadline){a.avrInstruction(cpu);cpu.tick();}
    eq(cpu.pc,word);
  }
  return {cpu,mem,c,d,pad,us,edge,read,packet,ee,untilPC,flash};
}
{
  // Observe the entire application startup, including DDR transitions.
  const s=board(2,image,'UASBXYM',true),red=[],blue=[],fall=[];
  const time=()=>s.cpu.cycles/8;
  s.c.addListener((v,old)=>{
    if((v^old)&2)red.push(time());
    eq(s.mem[0x27]&0x3c&~v,0);
  });
  s.d.addListener((v,old)=>{
    if((v^old)&8)blue.push(time());
    if((old&32)&&!(v&32))fall.push(time());
    eq(s.mem[0x2a]&6&~v,0);
  });
  for(let i=0;i<20;i++){
    s.us(99000);eq(s.read(),63);eq(s.mem[0x2b]&32,32);
    eq(s.packet(),Array(8).fill(63));s.us(590);
  }
  eq(fall.length,0);eq(red.length,20);eq(blue.length,20);
  for(let i=0;i<20;i++){
    eq(Math.abs(red[i]-blue[i])<2,true);
    eq(Math.abs(red[i]-100000*i)<500,true);
  }
  s.us(49000);
  eq(fall.length,48);eq(fall[0]>=2000000&&fall[0]<2000500,true);
  eq(s.read(),63);eq(s.ee.memory[1023],255);
  s.pad('');s.us(4000);
  eq(fall.length,52);eq(fall[48]>=2050000&&fall[48]<2050500,true);
  eq(s.read(),63);eq(s.ee.memory[0],2);quiet(s,600);
  console.log('10 synchronized flashes, first TH and normal scan (us)',fall[0],fall[48]);
}
{
  // Inject the interrupted arithmetic state before the first ISR instruction.
  const s=board(1);
  s.edge();s.untilPC(10);
  s.mem[1]=0x57;
  for(let n=0;s.flash[s.cpu.pc]!==0x9518;n++){
    eq(n<200,true);
    a.avrInstruction(s.cpu);s.cpu.tick();
  }
  eq(s.read(),51);eq(s.mem[1],0x57);
}
{
  const s=board(1);
  s.edge();s.us(11);eq(s.read(),51);
  s.edge();s.us(32);eq(s.read(),63);
  s.us(1700);s.untilPC(28);s.us(5);
  s.edge();s.us(35);eq(s.read(),51);
}
{
  // Hold a transaction across main-loop iterations while changing the pad.
  const s=board(1);
  s.pad('A');s.us(10000);s.edge();s.us(30);eq(s.read(),35);
  s.pad('B');
  for(const value of [63,35,63,32,63,35,63]){
    s.us(960);s.edge();s.us(30);eq(s.read(),value);
  }
  s.us(8000);eq(s.packet(2),[51,47]);
}
{
  const s=board();
  new Uint8Array(s.flash.buffer).set([0x4a,0x4d,0x42,0x31],0x7ffc);
  s.pad('UAS');s.us(500000);eq(s.ee.memory[1023],255);
  s.us(1900000);eq(s.ee.memory[1023],0xa6);eq(s.ee.memory[0],2);
}
for(const mode of [0,1,2]){
  const s=board(mode);
  const neutral=[[63,63,63,63,63,63,63,63],[51,63,51,63,48,63,51,63],[48,48,48,48,49,48,48,48]][mode];
  eq(s.read(),63);
  eq(s.packet(),neutral);
  s.us(16000);
  eq(s.packet(),neutral);
}
{
  const s=board(0);
  s.pad('L');s.us(7000);eq(s.read(),59);
  s.edge();s.us(8000);eq(s.read(),59);
}
{
  const s=board();
  s.packet();s.us(8000);
  s.pad('M');s.us(1050000);
  s.pad('');s.us(2100000);
  eq(s.ee.memory[0],2);
  s.pad('M');s.us(15000);s.pad('');s.us(2100000);eq(s.ee.memory[0],1);
}
for(const offset of [0,1700,2700,3100,3800]){
  const s=board();s.packet();s.us(12000+offset);s.packet();
  s.pad('Z');s.us(15500);
  const p=s.packet();eq(p.slice(6),[48,49]);
  s.us(15500);eq(s.packet().slice(6),[48,48]);
}
{
  const s=board();
  s.packet();s.us(10000);s.pad('Z');s.us(12000);
  s.packet(4);s.us(12000);
  eq(s.packet().slice(6),[48,49]);
}
for(const hz of [50,60]){
  const s=board();s.packet();
  for(let i=0;i<300;i++){
    s.pad(i%2?'R':'');s.us(1000000/hz-400);
    const p=s.packet();
    eq(p.slice(2),[48,48,49,48,48,48]);
    const x=(((p[0]&15)<<4)|(p[1]&15))<<24>>24;
    eq(x<=0 && x>=-11,true);
    eq(p.every(v=>(v&48)===48),true);
  }
}
function motion(s,n=8){
  const p=s.packet(n);
  return p.filter((_,i)=>!(i&1)).map((h,i)=>((h&15)<<4 | (p[2*i+1]&15))<<24>>24);
}
function mouse(program=image){
  const s=board(2,program);s.packet();s.us(10000);return s;
}
{
  const old=fs.readFileSync('dist/1.2/MSX/JOYMEGA.JM3').subarray(16);
  for(const ms of [40,60,75]){
    const s=mouse();
    keys(s,'R',ms);keys(s,'',12);
    eq(motion(s),[-1,0,16,0]);
    s.us(20000);eq(motion(s),[0,0,16,0]);
  }
  for(const hz of [50,60]){
    function repeat(program,key){
      const s=mouse(program);
      s.pad(key);
      for(let i=1;i<=hz/2;i++){
        s.us(1e6/hz-400);
        const [x,y]=motion(s);eq(y,0);
        if(i===1)eq(x,-1);
        else if(x<0)return Math.round(i*1000/hz);
      }
      throw Error('missing repeat');
    }
    const before=repeat(old,'R'), after=repeat(image,'R'), fine=repeat(image,'RC');
    eq(before-after>=50,true);
    eq(after>=80&&after<=110,true);
    eq(fine,repeat(old,'RC'));
    console.log('Second step',hz,'Hz: 1.2',before,'ms, 1.5',after,'ms, C',fine,'ms');
  }
}
{
  // The faster mouse scan must not shorten the update gesture.
  const s=mouse();
  new Uint8Array(s.flash.buffer).set([0x4a,0x4d,0x42,0x31],0x7ffc);
  s.pad('UAS');
  for(let i=0;i<99;i++){s.us(19600);s.packet();}
  eq(s.ee.memory[1023],255);
  s.us(50000);eq(s.ee.memory[1023],0xa6);
}
for(const c of ['','C']){
  const s=mouse();
  for(const [key,x,y] of [['L',1,0],['R',-1,0],['U',0,1],['D',0,-1],
                          ['LU',1,1],['RD',-1,-1],['RU',-1,1],['LD',1,-1]]){
    keys(s,key+c,8);keys(s,c,10);
    eq(motion(s),[x,y,16,0]);
    eq(motion(s),[0,0,16,0]); // another poll before main can publish
    s.us(8500);eq(motion(s),[0,0,16,0]);
  }
}
{
  const s=mouse();
  keys(s,'RDZ',9);keys(s,'',10);
  eq(motion(s,2),[-1]);s.us(8900);
  eq(motion(s),[0,-1,16,1]);
  eq(motion(s),[0,0,16,0]);
  for(const [key,z] of [['Y',-3],['Z',3]]){
    for(let i=0;i<3;i++){keys(s,key,10);keys(s,'',10);}
    eq(motion(s),[0,0,16,z]);
  }
}
for(const extra of [false,true]){
  const s=mouse(), trace=[];
  for(let i=1;i<=14;i++){
    if(i===14&&!extra) keys(s,'',19);
    else {keys(s,i===13?'RDZ':'RD',9);keys(s,'',10);}
    const p=motion(s),v=i===13?0:i===14&&extra?-2:-1;
    eq(p,[v,v,16,i===13?1:0]);
    trace.push(p);
  }
  s.us(18000);eq(motion(s),[0,0,16,0]);
  fs.writeFileSync('work/diagonal-'+Number(extra)+'.json',JSON.stringify(trace));
}
for(const hz of [50,60]){
  const s=mouse(), tick=()=>{s.us(1e6/hz-400);return motion(s);};
  s.pad('R');
  let steps=0;
  const samples=[];
  for(let i=1;i<=2*hz;++i){
    const [x,y]=tick();eq(y,0);eq(x<=0,true);
    if(i>hz+2)eq(hz===60?x===-8:x===-9||x===-10,true,'steady '+hz+' Hz: '+x);
    steps-=x;
    const ms=i*1000/hz;
    const target={100:2,200:10,300:22,500:65,700:134,1000:268,1500:508,2000:748}[ms];
    if(target){
      samples.push(steps);
      eq(Math.abs(steps-target)<=(ms<=100?0:ms<=300?1:5),true,ms+' ms: '+steps);
    }
  }
  console.log('Motion',hz,'Hz at 100/200/300/500/700/1000/1500/2000 ms',samples.join('/'));
  s.pad('RD');
  let diag=0;
  for(let i=0;i<hz/2;i++){
    const [x,y]=tick();eq(x<0&&y<0,true);diag-=y;
  }
  eq(Math.abs(diag-170)<=5,true,'diagonal '+diag);
  s.pad('R');eq(tick()[0]<=-5,true);
  s.pad('RC');
  tick();
  let fine=0;
  for(let i=0;i<hz;i++){
    const [x,y]=tick();eq(y,0);eq(x===0||x===-1,true);fine-=x;
  }
  eq(fine,20);
  s.pad('R');eq(Math.abs(tick()[0])<=1,true);
  s.pad('L');eq(tick()[0],1);
  s.pad('');eq(tick(),[0,0,16,0]);
  s.pad('UC');
  for(let i=1;i<=hz/2;++i){
    const [x,y]=tick();eq(x,0);eq(y===0||y===1,true);
    if(i<=hz/5)eq(y,i===1?1:0);
  }
}
{
  const s=mouse();s.pad('R');
  for(let i=0;i<60;i++){s.us(19600);motion(s);}
  s.pad('L');s.us(19600);eq(motion(s),[1,0,16,0]);
  s.us(19600);eq(motion(s),[0,0,16,0]);
  s.pad('');s.us(19600);eq(motion(s),[0,0,16,0]);
}
console.log('Single steps, partial reads, wheel, FF guard, acceleration and precision OK');
function ready(mode=2){
  const s=board(mode);s.us(540000);return s;
}
// Capture the two active-low trigger outputs at instruction resolution.
function monitor(s) {
  const edges=[[],[]];
  const t0=s.cpu.cycles;
  s.d.addListener((v,old)=>{
    for(let i=0;i<2;++i){
      const mask=2<<i;
      if((v^old)&mask) edges[i].push([(s.cpu.cycles-t0)/8,!(v&mask)]);
    }
  });
  return edges;
}
function keys(s,k,ms){s.pad(k);s.us(ms*1000);}
function quiet(s,ms=120){
  const log=monitor(s);
  s.us(ms*1000);
  eq(s.read()&48,48);
  eq(log,[[],[]]);
}
{
  const s=ready(),[x,y]=monitor(s);
  keys(s,'X',65);keys(s,'',51);keys(s,'Y',68);keys(s,'',2060);
  for(const [edges,offset] of [[x,0],[y,116000]]){
    eq(edges[0][0]>=offset+8000 && edges[0][0]<offset+14500,true,JSON.stringify(edges[0]));
    eq(edges.length>=50,true);
    for(let i=1;i<edges.length;i++){
      const dt=edges[i][0]-edges[i-1][0];
      eq(Math.abs(dt-41667)<30,true,'half-period '+dt);
      eq(edges[i][1],!(i&1));
    }
    const hz=24000000/(edges[48][0]-edges[0][0]);
    console.log('Autofire',edges===x?'A':'B',hz.toFixed(4),'Hz, first edge',Math.round(edges[0][0]-offset),'us');
    eq(Math.abs(hz-12)<0.001,true);
    for(const fps of [50,60]) for(let phase=0;phase<10;phase++){
      let n=0,prev=false;
      for(let f=0;f<fps*2;f++){
        const time=edges[0][0]+(f+phase/10)*1e6/fps;
        const level=edges.filter(([t])=>t<=time).at(-1)[1];
        if(level&&!prev)++n;
        prev=level;
      }
      eq(n,24);
    }
  }
  keys(s,'XY',55);keys(s,'',20);quiet(s);
}
for(const duration of [80,235,265,580]){
  const s=ready(),[x,y]=monitor(s);
  keys(s,'XY',duration);
  eq(x.length>=2&&y.length>=2,true);
  keys(s,'',15);
  if(duration<250){
    const before=[x.length,y.length];
    keys(s,'',160);
    eq(x.length>before[0]+2 && y.length>before[1]+2,true);
    keys(s,'Z',20);keys(s,'',20);
  }
  quiet(s);
}
for(const [trigger,cancel,bit] of [['X','A',16],['Y','B',32],['Y','C',32]]){
  const s=ready();
  keys(s,trigger,65);
  keys(s,trigger+cancel,95);eq(s.read()&bit,0);
  keys(s,trigger,20);quiet(s,300);
  keys(s,'',20);quiet(s);
}
{
  const s=ready();
  keys(s,'XY',60);keys(s,'',80);
  keys(s,'A',30);keys(s,'',25);
  const [a,b]=monitor(s);keys(s,'',150);
  eq(a,[]);eq(b.length>=3,true);
  keys(s,'Z',15);keys(s,'',25);quiet(s);
}
{
  const s=ready(1);
  keys(s,'XY',15);
  eq(s.packet(),[51,63,51,63,48,57,51,63]);
  keys(s,'XY',1100);quiet(s);
  keys(s,'',20);quiet(s);
}
{
  // Same first scan, then all receiver pins high. Reproduce the 1.3 fault.
  const old=fs.readFileSync('dist/1.3/MSX/JOYMEGA.JM3').subarray(16);
  const before=board(2,old,'Y');
  before.pad('none');
  const [a,b]=monitor(before);before.us(600000);
  eq(a,[]);eq(b.length>=14,true);
  for(const key of ['Y','X','XYM','none']){
    const s=board(2,image,key);
    s.pad('none');quiet(s,610);eq(s.ee.memory[0],2);
    eq(s.mem[0x28]&2,2);eq(s.mem[0x2b]&8,0);
  }
}
{
  const s=board(2,image,'XYM');
  quiet(s,650);s.pad('');quiet(s,2200);eq(s.ee.memory[0],2);
  keys(s,'XYM',6);s.pad('');quiet(s,2200);eq(s.ee.memory[0],2);
  keys(s,'XY',40);keys(s,'',30);
  const [x,y]=monitor(s);s.us(140000);
  eq(x.length>=3&&y.length>=3,true);
  keys(s,'none',65);quiet(s);
  s.pad('XY');quiet(s);s.pad('');quiet(s);
  keys(s,'Y',40);keys(s,'none',5);keys(s,'Y',60);s.pad('');quiet(s);
}
{
  const s=board();
  keys(s,'LAB',12);eq(s.read(),11);
  keys(s,'SC',12);eq(s.read(),15);
  keys(s,'',300);keys(s,'XYM',60);s.pad('');quiet(s,2200);
  eq(s.ee.memory[0],2);
}
{
  const s=ready();
  keys(s,'Y',80);keys(s,'',5);keys(s,'Y',240);
  keys(s,'',20);quiet(s);
  keys(s,'Y',40);keys(s,'',40);keys(s,'none',12);
  const [,y]=monitor(s);keys(s,'',180);eq(y.length>=4,true);
  keys(s,'Z',20);quiet(s);
}
console.log("Startup, transient inputs, unplug, reconnect and adapter regression tests OK");
