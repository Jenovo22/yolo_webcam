// Notification contract: only a successfully scheduled tone commits cooldown.
const assert = require('node:assert/strict');
const {AlertPolicy} = require('../static/alerts.js');
let count=0;
function equal(actual,expected,message){assert.equal(actual,expected,message);count++;}
const policy=new AlertPolicy(15000),base=Date.parse('2026-12-04T10:00:00Z');
const event=(id,offset=0,extra={})=>({id,time:new Date(base+offset).toISOString(),kind:'detection',detections:[{label:'knife',confidence:.9}],...extra});
const options=(now,enabled=true)=>({enabled,now,wallNow:base+now});
equal(policy.consume(event('muted'),options(0,false)),false,'muted result is silent');
equal(policy.lastSound,-Infinity,'muted observation does not reserve cooldown');
equal(policy.consume(event('first',100),options(100)),true,'first event after enabling is eligible immediately');
equal(policy.lastSound,-Infinity,'eligibility does not imply successful tone');
equal(policy.consume(event('schedule-failed',200),options(200)),true,'rejected scheduling leaves the next event eligible');
policy.played(200);
equal(policy.lastSound,200,'commit only after the caller schedules a tone');
equal(policy.consume(event('same-period',300),options(300)),false,'actual tone starts cooldown');
equal(policy.lastSound,200,'suppression does not extend cooldown');
equal(policy.consume(event('after-cooldown',15200),options(15200)),true);
equal(policy.consume(event('after-cooldown',15200),options(15201)),false,'event IDs deduplicate');
equal(policy.consume(event('replay',15300,{replayed:true}),options(15300)),false,'backfill is silent');
equal(policy.lastSound,200,'backfill cannot consume cooldown');
equal(policy.consume(event('old',-20000),options(16000)),false,'stale history is silent');
equal(policy.consume(event('future',80000),options(16000)),false,'future timestamp is invalid');
equal(policy.consume(event('clear',16000,{kind:'detection_clear',detections:[]}),options(16000)),false,'clearing a class set never sounds');
console.log('Alert policy: '+count+' assertions OK');
