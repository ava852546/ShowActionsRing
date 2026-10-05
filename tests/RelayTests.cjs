const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const path = require('node:path');
const source = fs.readFileSync(path.join(__dirname, '../src/RelayExpression.h'), 'utf8');
const expression = source.match(/R"js\(([\s\S]*)\)js"/)[1];
const flush = () => new Promise(setImmediate);

function fixture() {
  const listeners = [], sent = [], timers = new Map();
  let seq = 0;
  const context = {
    window:{}, Map, crypto:{randomUUID:()=>String(++seq)},
    setTimeout:(fn)=>{const id=++seq;timers.set(id,fn);return id;},
    clearTimeout:id=>timers.delete(id),
    electronNet:{getState:async()=>'open',onMessage:fn=>listeners.push(fn),send:raw=>sent.push(JSON.parse(raw))}
  };
  vm.createContext(context);
  return {context,listeners,sent,timers,run:()=>vm.runInContext(expression,context),reply:m=>listeners.forEach(fn=>fn(m))};
}
(async()=>{
  const f=fixture();
  const first=f.run();
  await flush();
  assert.equal(f.sent[0].path,'/radial_menu/show');
  f.reply({msgId:'other-request',result:{code:'SUCCESS'}});
  assert.equal(f.context.window.__showActionsRingRelayV1.pending.size,1);
  f.reply(JSON.stringify({msgId:f.sent[0].msg_id,result:{code:'SUCCESS'}}));
  assert.equal((await first).ok,true);
  assert.equal(f.timers.size,0);
  const second=f.run();
  await flush();
  assert.equal(f.listeners.length,1,'Repeated launches must not accumulate listeners');
  f.reply({msgId:f.sent[1].msg_id,result:{code:'NOT_SUPPORTED',what:'Unavailable'}});
  assert.equal((await second).code,'NOT_SUPPORTED');
  const timed=f.run();
  await flush();
  for(const timer of f.timers.values())timer();
  assert.equal((await timed).code,'NO_RESPONSE');
  assert.equal(f.context.window.__showActionsRingRelayV1.pending.size,0);
  const broken=fixture();
  broken.context.electronNet.send=()=>{throw new Error('closed');};
  assert.equal((await broken.run()).code,'SEND_FAILED');
  assert.equal(broken.timers.size,0);
  assert.equal(broken.context.window.__showActionsRingRelayV1.pending.size,0);
  const absent=fixture();
  delete absent.context.electronNet;
  assert.equal((await absent.run()).code,'NOT_READY');
  const starting=fixture();
  starting.context.electronNet.getState=async()=>'opening';
  assert.equal((await starting.run()).code,'NOT_READY');
  assert.equal(starting.sent.length,0,'Do not send while Options+ is still connecting');
  assert.equal(starting.listeners.length,0);
  console.log('Relay response matching, errors, timeout cleanup and listener reuse tests passed.');
})().catch(error=>{console.error(error);process.exitCode=1;});
