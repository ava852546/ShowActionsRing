#pragma once

// Reuse the UI's connection. Never call createConnection(), which replaces its socket.
constexpr char kRelayExpression[] = R"js(
(async () => {
  if (typeof electronNet === 'undefined' || typeof electronNet.send !== 'function')
    return {ok:false, code:'NOT_READY'};
  if (typeof electronNet.getState !== 'function')
    return {ok:false, code:'UNSUPPORTED_INTERFACE'};
  try {
    if (await electronNet.getState() !== 'open') return {ok:false, code:'NOT_READY'};
  } catch { return {ok:false, code:'NOT_READY'}; }
  const key = '__showActionsRingRelayV1';
  if (!window[key]) {
    const pending = new Map();
    electronNet.onMessage(raw => {
      let message = raw;
      if (typeof message === 'string') {
        try { message = JSON.parse(message); } catch { return; }
      }
      const id = message && (message.msgId || message.msg_id);
      const complete = pending.get(id);
      if (complete) { pending.delete(id); complete(message); }
    });
    window[key] = {pending};
  }
  const pending = window[key].pending;
  const id = 'show-actions-ring-' + crypto.randomUUID();
  return await new Promise(resolve => {
    const timer = setTimeout(() => {
      pending.delete(id);
      resolve({ok:false, code:'NO_RESPONSE'});
    }, 6000);
    pending.set(id, message => {
      clearTimeout(timer);
      const code = message.result && message.result.code;
      resolve({ok:code === 'SUCCESS', code:code || 'INVALID_RESPONSE', detail:message.result && message.result.what || ''});
    });
    try {
      electronNet.send(JSON.stringify({
        msg_id:id, verb:'SET', path:'/radial_menu/show',
        payload:{'@type':'type.googleapis.com/logi.protocol.radial_menu.ShowMenu'}
      }));
    } catch (error) {
      clearTimeout(timer);
      pending.delete(id);
      resolve({ok:false, code:'SEND_FAILED', detail:String(error)});
    }
  });
})()
)js";
