'use strict';
const {initializeApp}=require('firebase-admin/app');
const {getFirestore}=require('firebase-admin/firestore');
const {getStorage}=require('firebase-admin/storage');
const {getMessaging}=require('firebase-admin/messaging');
const {onCall,HttpsError}=require('firebase-functions/v2/https');
const {onSchedule}=require('firebase-functions/v2/scheduler');
const {createHash}=require('node:crypto');
initializeApp();
const db=getFirestore();
const day=86400000;
const user=id=>db.collection('users').doc(id);
const contact=(u,v)=>user(u).collection('contacts').doc(v);
const mailbox=(u,id)=>user(u).collection('mail').doc(id);
const profile=u=>user(u).collection('settings').doc('profile');
const file=id=>getStorage().bucket().file('voice/'+id+'.wav');
function check(ok,msg='Invalid request.',code='invalid-argument'){
  if(!ok) throw new HttpsError(code,msg);
}
function valid(s){return typeof s==='string' && /^[a-zA-Z0-9_-]{1,128}$/.test(s);}
function wave(data){
  check(typeof data==='string' && data.length<=426728);
  const b=Buffer.from(data,'base64');
  const u=i=>b.readUInt32LE(i);
  check(b.length>44 && b.length<=320044 && b.length%2===0 &&
    u(0)===0x46464952 && u(4)===b.length-8 && u(8)===0x45564157 &&
    u(12)===0x20746d66 && u(16)===16 && u(20)===0x10001 &&
    u(24)===16000 && u(28)===32000 && u(32)===0x100002 &&
    u(36)===0x61746164 && u(40)===b.length-44,'Invalid recording.');
  return b;
}
async function quota(t,uid,kind,limit){
  const ref=user(uid).collection('limits').doc(kind);
  const entry=(await t.get(ref)).data(), date=Math.floor(Date.now()/day);
  const count=entry?.date===date?entry.count:0;
  check(count<limit,'Daily limit reached. Try tomorrow.','resource-exhausted');
  t.set(ref,{date,count:count+1});
}
async function relation(uid,peer,op){
  check(valid(peer) && uid!==peer);
  const a=contact(uid,peer), b=contact(peer,uid);
  await db.runTransaction(async t=>{
    const [own,other,mine,theirs]=await t.getAll(a,b,profile(uid),profile(peer));
    const left=own.get('state'),right=other.get('state');
    if(op==='block'){t.set(a,{id:peer,state:'blocked',name:own.get('name')||'Blocked'});
      if(right!=='blocked') t.delete(b);return;}
    if(op==='remove'){
      t.delete(a);if(right!=='blocked') t.delete(b);return;
    }
    check(mine.exists && theirs.exists && left!=='blocked' && right!=='blocked',
      'This invitation isn’t available. Check the friend code.','permission-denied');
    if(op==='invite'){
      check(!left && !right,'Invitation already exists.');
      await quota(t,uid,'invites',30);
    }else{
      check(left==='incoming' && right==='sent','No pending invitation.');
      for(const id of [uid,peer]){
        const friends=await t.get(user(id).collection('contacts').where('state','==','accepted').limit(64));
        check(friends.size<64,'Friend list full.','resource-exhausted');
      }
    }
    t.set(a,{id:peer,name:theirs.get('name'),state:op==='invite'?'sent':'accepted'});
    t.set(b,{id:uid,name:mine.get('name'),state:op==='invite'?'incoming':'accepted'});
  });
}
async function eligible(t,uid,to){
  const links=await t.getAll(...to.flatMap(v=>[contact(uid,v),contact(v,uid)]));
  check(links.every(l=>l.get('state')==='accepted'),'Choose accepted friends only.','permission-denied');
}
async function send(uid,{id,to,audio}){
  check(valid(id) && id.length>=16 && Array.isArray(to) && to.length>0 && to.length<=64 &&
    new Set(to).size===to.length && to.every(v=>valid(v)&&v!==uid));
  const bytes=wave(audio);
  const sha=createHash('sha256').update(bytes).digest('hex');
  const ref=db.collection('notes').doc(id);
  const fresh=await db.runTransaction(async t=>{
    const old=(await t.get(ref)).data();
    if(old){
      check(old.sender===uid && old.sha===sha && JSON.stringify(old.to)===JSON.stringify(to),
        'Note ID already used.','already-exists');
      return !old.published;
    }
    await eligible(t,uid,to);
    await quota(t,uid,'notes',100);
    t.create(ref,{sender:uid,sha,to,published:false,expires:Date.now()+day});
    return true;
  });
  if(!fresh) return;
  // Only validated bytes can reach this path. Retries are immutable.
  try{await file(id).save(bytes,{resumable:false,contentType:'audio/wav',preconditionOpts:{ifGenerationMatch:0}});}
  catch(e){if(Number(e.code)!==412) throw e;}
  const notify=await db.runTransaction(async t=>{
    const draft=await t.get(ref);
    if(draft.get('published')) return false;
    check(draft.get('sha')===sha && draft.get('expires')>Date.now());
    await eligible(t,uid,to);
    const created=Date.now(),expires=created+30*day;
    const common={id,created,expires,sender:uid,sha,seconds:Math.ceil((bytes.length-44)/32000)};
    t.update(ref,{published:true,expires});
    t.create(mailbox(uid,id),{...common,to,receipts:Object.fromEntries(to.map(v=>[v,'accepted']))});
    for(const peer of to)t.create(mailbox(peer,id),{...common,state:'accepted'});
    return true;
  });
  if(notify && !process.env.FUNCTIONS_EMULATOR){
    const devices=await db.getAll(...to.map(v=>user(v)));
    const tokens=devices.map(s=>s.get('token')).filter(Boolean);
    if(tokens.length) await getMessaging().sendEachForMulticast({tokens,data:{type:'mail'},
      notification:{title:'Klippy',body:'A new voice note is waiting.'}}).catch(()=>{});
  }
}
async function handle(uid,d){
  const {op,id}=d;
  switch(op){
    case 'profile':{
      check(typeof d.name==='string' && d.name.trim() && Buffer.byteLength(d.name)<=63 && !/[\r\n\0]/.test(d.name));
      const buddies=await user(uid).collection('contacts').where('state','in',['accepted','incoming','sent']).get();
      await profile(uid).set({name:d.name.trim()});
      for(const buddy of buddies.docs) await db.runTransaction(async t=>{
        const other=contact(buddy.id,uid);
        const state=(await t.get(other)).get('state');
        if(state && state!=='blocked')t.update(other,{name:d.name.trim()});
      });
      return;
    }
    case 'token':check(typeof d.token==='string' && d.token.length<=4096);
      await user(uid).set({token:d.token},{merge:true});return;
    case 'invite':case 'accept':case 'remove':case 'block':return relation(uid,id,op);
    case 'send':return send(uid,d);
    case 'clip':{
      check(valid(id));
      const note=(await mailbox(uid,id).get()).data();
      check(note && note.expires>Date.now(),'Note unavailable.','permission-denied');
      if(note.sender!==uid)check((await contact(uid,note.sender).get()).get('state')==='accepted',
        'Sender no longer connected.','permission-denied');
      const [audio]=await file(id).download();
      return {audio:audio.toString('base64')};
    }
    case 'delete':case 'receipt':{
      check(valid(id));
      await db.runTransaction(async t=>{
        const mine=mailbox(uid,id),record=await t.get(mine);
        if(!record.exists)return;
        const sender=record.get('sender'), ref=db.collection('notes').doc(id);
        if(op==='delete'){
          const root=await t.get(ref);
          if(root.exists){
            const hidden=[...new Set([...(root.get('hidden')||[]),uid])];
            t.update(ref,hidden.length===root.get('to').length+1?{hidden,expires:0}:{hidden});
          }
          t.delete(mine);return;
        }
        check(uid!==sender && ['delivered','played'].includes(d.state));
        const sent=mailbox(sender,id);
        const copy=await t.get(sent);
        if(record.get('state')==='played')return;
        t.update(mine,{state:d.state});
        if(copy.exists)t.update(sent,{receipts:{...copy.get('receipts'),[uid]:d.state}});
      });return;
    }
    default:throw new HttpsError('invalid-argument','Unknown mailbox action.');
  }
}
exports.mailbox=onCall({region:'us-central1',maxInstances:5},async req=>{
  check(req.auth && valid(req.auth.uid),'Sign in first.','unauthenticated');
  return (await handle(req.auth.uid,req.data))||{ok:true};
});
exports.expireNotes=onSchedule('every 60 minutes',async()=>{
  const overdue=await db.collection('notes').where('expires','<=',Date.now()).limit(250).get();
  for(const doc of overdue.docs){
    const {sender,to}=doc.data();
    await file(doc.id).delete({ignoreNotFound:true});
    const batch=db.batch();
    for(const uid of [sender,...to])batch.delete(mailbox(uid,doc.id));
    batch.delete(doc.ref);
    await batch.commit();
  }
});
