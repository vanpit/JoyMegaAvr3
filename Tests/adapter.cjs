const a=require('avr8js'),fs=require('fs'),eq=require('assert/strict').deepEqual;
const image=fs.readFileSync('work/app.bin');
function board(mode=2){
  const flash=new Uint16Array(16384);
  new Uint8Array(flash.buffer).set(image);
  const cpu=new a.CPU(flash,2048), mem=cpu.data;
  const [b,c,d]=[a.portBConfig,a.portCConfig,a.portDConfig].map(p=>new a.AVRIOPort(cpu,p));
  const ee=new a.EEPROMMemoryBackend(1024);
  ee.memory[0]=mode;
  new a.AVREEPROM(cpu,ee);
  new a.AVRTimer(cpu,a.timer0Config);
  new a.AVRTimer(cpu,a.timer1Config);
  let high=false, phase=0, keys='',armed=false;
  function pad(s=keys){
    keys=s;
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
    if(armed)phase=(phase+1)%8;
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
  us(2000);armed=true;
  function untilPC(word){
    const deadline=cpu.cycles+40000;
    while(cpu.pc!==word && cpu.cycles<deadline){a.avrInstruction(cpu);cpu.tick();}
    eq(cpu.pc,word);
  }
  return {cpu,mem,d,pad,us,edge,read,packet,ee,untilPC,flash};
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
console.log("Adapter regression tests OK");
