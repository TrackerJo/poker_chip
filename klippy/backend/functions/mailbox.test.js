const {test}=require('node:test');
const assert=require('node:assert/strict');
const {randomUUID}=require('node:crypto');
const {initializeTestEnvironment,assertFails,assertSucceeds}=require('@firebase/rules-unit-testing');
const {getDoc,doc,setDoc}=require('firebase/firestore');
const {ref,getBytes}=require('firebase/storage');
async function signup(){
  const r=await fetch('http://127.0.0.1:9201/identitytoolkit.googleapis.com/v1/accounts:signUp?key=demo',
    {method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({returnSecureToken:true,email:randomUUID()+'@example.test',password:randomUUID()})});
  const {localId,idToken}=await r.json();
  assert(localId);
  const call=async (op,params={})=>{
    const res=await fetch('http://127.0.0.1:5201/demo-klippy/us-central1/mailbox',{
      method:'POST',headers:{authorization:'Bearer '+idToken,'content-type':'application/json'},
      body:JSON.stringify({data:{op,...params}})});
    const message=await res.json();
    if(!res.ok)throw Error(message.error.status);
    return message.result;
  };
  await call('profile',{name:'Test'});
  return {call,id:localId};
}
test('friends, private audio, retry, mailbox access, blocking and deletion',async t=>{
  const env=await initializeTestEnvironment({projectId:'demo-klippy',firestore:{host:'127.0.0.1',port:8201},storage:{host:'127.0.0.1',port:9202}});
  t.after(()=>env.cleanup());
  const [a,b,c]=await Promise.all([signup(),signup(),signup()]);
  const bytes=Buffer.alloc(32044);
  [0x46464952,32036,0x45564157,0x20746d66,16,0x10001,16000,32000,0x100002,0x61746164,32000].forEach((v,i)=>bytes.writeUInt32LE(v,i*4));
  const id=randomUUID(), payload={id,to:[b.id],audio:bytes.toString('base64')};
  await assert.rejects(a.call('send',payload),/PERMISSION_DENIED/);
  await a.call('invite',{id:b.id});
  await b.call('accept',{id:a.id});
  await assert.rejects(a.call('send',{...payload,audio:'bad'}),/INVALID_ARGUMENT/);
  await a.call('send',payload);
  await a.call('send',payload);
  const ctx=env.authenticatedContext(a.id),db=ctx.firestore();
  const sent=doc(db,'users',a.id,'mail',id);
  await assertSucceeds(getDoc(sent));
  await assertFails(getDoc(doc(db,'users',b.id,'mail',id)));
  await assertFails(setDoc(sent,{spoof:true}));
  await assertFails(getBytes(ref(ctx.storage('gs://demo-klippy.appspot.com'),'voice/'+id+'.wav')));
  await assert.rejects(c.call('clip',{id}),/PERMISSION_DENIED/);
  assert.equal((await b.call('clip',{id})).audio,payload.audio);
  for(const state of ['delivered','played','delivered'])await b.call('receipt',{id,state});
  assert.equal((await getDoc(sent)).data().receipts[b.id],'played');
  await a.call('delete',{id});
  assert.equal((await b.call('clip',{id})).audio,payload.audio);
  await b.call('block',{id:a.id});
  await assert.rejects(a.call('send',{...payload,id:randomUUID()}),/PERMISSION_DENIED/);
  await assert.rejects(a.call('clip',{id}),/PERMISSION_DENIED/);
  await b.call('delete',{id});
});
