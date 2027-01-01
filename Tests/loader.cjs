// Run real AVR instructions, with a page-buffer model for avr8js' missing SPM.
const a=require('avr8js'),fs=require('fs'),assert=require('node:assert/strict');
const {crc32}=require('node:zlib');
const trace=JSON.parse(fs.readFileSync('work/trace.json'));
const image=fs.readFileSync('work/release/MSX/JOYMEGA.JM3');
const size=0x2400,meta=0x6c00;
function factory(path){
  const flash=Buffer.alloc(32768,255);
  for(const line of fs.readFileSync(path,'ascii').trim().split(/\r?\n/)){
    const row=Buffer.from(line.slice(1),'hex');
    assert.equal(row.reduce((x,y)=>x+y,0)%256,0);
    if(!row[3])row.copy(flash,row.readUInt16BE(1),4,4+row[0]);
  }
  return flash;
}
const original=factory('work/release/ISP/FACTORY.HEX');
function crc(buf){
  let c=65535;
  for(let b of buf){
    c^=b<<8;
    for(let i=0;i<8;i++)c=((c<<1)^(c&32768?4129:0))&65535;
  }
  return c;
}
assert.deepEqual(original.subarray(0,size),image.subarray(16));
assert.deepEqual(original.subarray(size,2*size),image.subarray(16));
assert.equal(crc32(image.subarray(16)),image.readUInt32LE(10));
function machine(source,mode='chord',failWrite=false){
  const words=new Uint16Array(16384),flash=Buffer.from(words.buffer);
  flash.set(source);
  const c=new a.CPU(words,2048),m=c.data;
  const [b,p,d]=[a.portBConfig,a.portCConfig,a.portDConfig].map(x=>new a.AVRIOPort(c,x));
  const e=new a.EEPROMMemoryBackend(1024);
  e.memory[0]=1;
  if(mode==='request')e.memory[1023]=0xa6;
  new a.AVREEPROM(c,e);
  new a.AVRTimer(c,a.timer1Config);
  b.setPin(7,mode!=='chord');b.setPin(2,mode!=='chord');d.setPin(6,mode!=='chord');
  c.pc=0x3800;
  let buf=Buffer.alloc(128,255),writes=[],duringCopy;
  function step(){
    if(words[c.pc]===0x95e8){
      const z=m[30]+256*m[31],x=z&~127;
      assert(c.pc>=0x3800 && x<0x6d00);
      switch(m[0x57]){
        case 3:flash.fill(255,x,x+128);
          if(x<size&&!duringCopy)duringCopy=Buffer.from(flash);
          break;
        case 1:buf[z&127]=m[0];buf[(z&127)+1]=m[1];break;
        case 5:if(!failWrite)flash.set(buf,x);buf.fill(255);writes.push(x);break;
        case 17:break;
        default:throw Error('SPM '+m[0x57]);
      }
      if(m[0x57]===3 || m[0x57]===5)c.cycles+=8*4500;
      m[0x57]=0;
      c.pc++;c.cycles+=4;
    }else a.avrInstruction(c);
    c.tick();
  }
  function us(t){
    const end=c.cycles+Math.round(t*8);
    while(c.cycles<end && c.pc)step();
  }
  function nib(){
    const x=m[0x28];
    return ((x>>5)&1)|((x>>3)&2)|((x>>1)&4)|((x<<1)&8);
  }
  while(!m[0x27]&&c.pc&&c.cycles<12000000)step();
  assert(c.cycles<12000000);
  assert.equal(e.memory[0],1);assert.equal(e.memory[1023],255);
  us(500);
  function send(pulses,status=0){
    for(let i=0;i<pulses.length;i++){
      const [gap,w]=pulses[i];
      us(i?gap:250);
      d.setPin(0,true);us(w);d.setPin(0,false);
    }
    const start=c.cycles;
    while(nib()!=10&&c.cycles-start<12000000&&c.pc)step();
    if(nib()!=10)throw Error('no ACK at '+(c.pc*2).toString(16)+' nibble '+nib()+' pulses '+pulses.length);
    us(24);
    const reply=Buffer.alloc(18);
    for(let i=0;i<36;i++){
      d.setPin(0,true);us(55);
      reply[i>>1]=(reply[i>>1]<<4)|nib();
      us(22);d.setPin(0,false);us(60);
    }
    assert.equal(reply.readUInt16LE(16),crc(reply.subarray(0,16)),reply.toString('hex'));
    assert.equal(reply[7],status,reply.toString('hex'));
    assert.deepEqual(reply.subarray(0,4),Buffer.from('JM\x01\x03'));
    return reply;
  }
  return {flash,c,us,send,writes,cut:()=>duringCopy};
}
function request(cmd){
  const buf=Buffer.from([cmd,0,9,0,0]);buf.writeUInt16LE(crc(buf.subarray(0,3)),3);
  return [[0,586],[60,42],[60,121],...Array.from({length:40},(_,i)=>[65,buf[i>>3]&(128>>(i%8))?121:42])];
}
assert.equal(machine(original,'normal').c.pc,0);
const first=machine(original,'request');
assert.equal(first.send(trace[0])[8],1);
first.send(request(5),5);
first.send(trace[2],3);
const bad=structuredClone(trace[1]);bad[32][1]=bad[32][1]>80?42:121;
first.send(bad,1);
assert.deepEqual(first.writes,[]);
console.log('Factory boot, EEPROM request, bad CRC, page ordering, missing backup OK');
const failed=machine(original,'chord',true);
failed.send(trace[1]);failed.send(trace[2],4);
assert.deepEqual(failed.flash,original);
const empty=Buffer.from(original);empty.fill(255,0,0x7000);
const recovery=machine(empty,'normal');
assert.equal(recovery.send(trace[0])[14],0);
recovery.send(request(6),5);
for(let i=1;i<=74;i++)recovery.send(trace[i]);
assert.deepEqual(recovery.flash,original);
console.log('SPM failure and installation without a valid slot OK');
const prev=process.argv[2]||'1.4';
assert.ok(['1.0','1.1','1.2','1.3','1.4'].includes(prev));
const old=factory('dist/'+prev+'/ISP/FACTORY.HEX');
assert.deepEqual(old.subarray(0x7000),original.subarray(0x7000));
assert.deepEqual(old.subarray(0,size),fs.readFileSync('dist/'+prev+'/MSX/JOYMEGA.JM3').subarray(16));
const s=machine(old);
assert.deepEqual([...s.send(trace[0]).subarray(8,10)],prev.split('.').map(Number));
s.send(trace[1]);
s.send(trace[2]);
s.send(trace[2]);
// Even if the previous update was interrupted and its session still matches,
// PROBE must leave the loader's Flash and page counter alone.
const probe=JSON.parse(fs.readFileSync('work/probe-trace.json'));
const snapshot=Buffer.from(s.flash), writeCount=s.writes.length;
assert.equal(probe.length,73);
s.send(probe[0]);
for(let i=1;i<=72;i++){
  const q=probe[i];
  for(let j=0;j<8;j++)q[19+j]=trace[2][19+j];
  const buf=Buffer.alloc(131);
  for(let j=0;j<1048;j++)buf[j>>3]|=(q[3+j][1]>80?128:0)>>(j%8);
  const sum=crc(buf);
  for(let j=0;j<16;j++)q[1051+j][1]=(sum&(1<<((j&8)+7-(j&7))))?121:42;
  assert.equal(s.send(q,3)[5],127+i);
}
assert.equal(s.writes.length,writeCount);
assert.deepEqual(s.flash,snapshot);
console.log('PROBE 72 long packets during an interrupted session, no SPM OK');
assert.deepEqual(machine(s.flash,'normal').flash.subarray(0,size),old.subarray(0,size));
console.log('Interrupted transfer and duplicate page OK');
for(let i=3;i<74;i++)s.send(trace[i]);
const ack=s.send(trace[74]);
assert.deepEqual([...ack.subarray(8,10)],[1,5]);assert.equal(ack[15],1);
assert.equal(ack.readUInt32LE(10),image.readUInt32LE(10));
assert.deepEqual(s.flash.subarray(0,size),image.subarray(16));
assert.deepEqual(s.flash.subarray(0x7000),original.subarray(0x7000));
assert.deepEqual(machine(s.cut(),'normal').flash,s.flash);
const corrupt=Buffer.from(s.flash);corrupt[2*size+40]^=1;
assert.deepEqual(machine(corrupt,'normal').flash.subarray(0,size),old.subarray(0,size));
console.log('72 Z80 pages, commit, repair after simulated reset during copy, damaged slot OK');
const rollback=machine(s.flash);
const out=rollback.send(request(5));
assert.deepEqual([...out.subarray(8,10)],prev.split('.').map(Number));assert.equal(out[15],0);
assert.equal(out.readUInt32LE(10),crc32(old.subarray(0,size)));
assert.deepEqual(rollback.flash.subarray(0,size),old.subarray(0,size));
s.send(trace[75]);s.us(15000);assert.equal(s.c.pc,0);
console.log('Factory '+prev+' -> 1.5, rollback to '+prev+' and RUN OK');
