// Model cyfrowy, Node.js + avr8js@0.21.0. SymbOS 4 MSX.
const a=require('avr8js'),fs=require('node:fs');
const image=fs.readFileSync('work/app.bin');
const frames=256;
function measure(direction,hz,slow){
  const flash = new Uint16Array(16384);
  new Uint8Array(flash.buffer).set(image);
  const cpu=new a.CPU(flash,2048), mem=cpu.data;
  const b=new a.AVRIOPort(cpu,a.portBConfig), c=new a.AVRIOPort(cpu,a.portCConfig);
  const d=new a.AVRIOPort(cpu,a.portDConfig);
  const ee=new a.EEPROMMemoryBackend(1024);
  ee.memory[0]=2;
  new a.AVREEPROM(cpu,ee);
  new a.AVRTimer(cpu,a.timer0Config);
  new a.AVRTimer(cpu,a.timer1Config);
  let high=false, phase=0, active=false;
  // Pad 6-przyciskowy, fazy TH 0..7.
  function pad(){
    const base=phase!==5 && phase!==6 && phase!==7;
    const lr=!(phase%2) && phase!==6;
    b.setPin(0,phase===6 ? true : ![1,3,5].includes(phase));
    b.setPin(1,phase===6 || phase===7 || (lr && !(active&&direction.includes('R'))));
    d.setPin(6,phase!==5);
    d.setPin(7,phase!==5 && !(base&&active&&direction.includes('D')));
    b.setPin(2,!(active&&slow&&!(phase%2)));
    b.setPin(7,true);
  }
  pad();
  d.addListener((v,old)=>{
    if(!((v^old)&32))return;
    if(active)phase=(phase+1)%8;
    pad();
  });
  function until(t){while(cpu.cycles<Math.round(t)){a.avrInstruction(cpu);cpu.tick();}}
  function read(){
    const x=mem[0x28], y=mem[0x2b];
    return ((x>>5)&1)|((x>>3)&2)|((x>>1)&4)|((x<<1)&8)|((y<<3)&48);
  }
  // PSG strobe and sample offsets in Z80 T-states.
  const clock=[0,700,994,1265,1570,1841,2135,2406],sample=[603,874,1168,1439,1744,2015,2309,2580];
  const k=8000000/3579545;
  function packet(t){
    const data=[];
    for(let i=0;i<8;i++){
      until(t+clock[i]*k); high=!high; d.setPin(0,high);
      until(t+sample[i]*k); data.push(read());
    }
    return data;
  }
  const start=2052000*8; // after receiver stabilization and discarded scans
  until(start);active=true;pad();packet(start);
  const result=[];
  for(let i=1;i<=frames;i++){
    const p=packet(start+i*8000000/hz);
    const val=n=>((p[n]&15)<<4)|(p[n+1]&15);
    result.push([val(0),val(2),val(4),val(6)]);
  }
  return result;
}
const results={};
for(const hz of [50,60])for(const dir of ['R','D','RD'])for(const slow of [false,true]){
  const label=hz+'-'+dir+(slow?'-slow':'');
  results[label]=measure(dir,hz,slow);
}
console.log(JSON.stringify(results));
