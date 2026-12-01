#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Minimal, single-client DHCPv4 responder for an explicitly isolated link.
// Fixed server .178, one lease .176, no gateway/DNS, no DHCP relay support.
namespace training_dhcp {
static const uint8_t serverIp[4] = {192,168,4,178};
static const uint8_t leaseIp[4] = {192,168,4,176};
static const uint8_t mask[4] = {255,255,254,0};
static const uint8_t cookie[4] = {99,130,83,99};
static const uint8_t zero[4] = {0,0,0,0};
// Two-hour lease: the onboarding server itself is deliberately time-limited.
static const uint8_t leaseSeconds[4] = {0,0,28,32};
struct State { bool locked=false; bool declined=false; bool acked=false; uint8_t mac[6]={}; };
// Return DHCP message type (2=OFFER, 5=ACK, 6=NAK), or zero for ignore.
// Reply buffer must hold at least 300 bytes. No dynamic allocation.
static uint8_t respond(State& state, const uint8_t* in, size_t n, uint8_t* out, size_t cap) {
  if(n<241 || cap<300 || in[0]!=1 || in[1]!=1 || in[2]!=6 || in[3]!=0 ||
     memcmp(in+24,zero,4) || memcmp(in+236,cookie,4) || state.declined) return 0;
  const uint8_t* requested=nullptr; const uint8_t* selected=nullptr;
  uint8_t type=0; bool ended=false;
  for(size_t pos=240; pos<n;) {
    uint8_t opt=in[pos++];
    if(opt==0) continue;
    if(opt==255){ended=true; break;}
    if(pos>=n) return 0;
    size_t len=in[pos++]; if(len>n-pos) return 0;
    if(opt==53){if(len!=1 || type) return 0; type=in[pos];}
    if(opt==50){if(len!=4 || requested) return 0; requested=in+pos;}
    if(opt==54){if(len!=4 || selected) return 0; selected=in+pos;}
    pos+=len;
  }
  if(!ended || !type || (selected && memcmp(selected,serverIp,4))) return 0;
  if(state.locked && memcmp(state.mac,in+28,6)) return 0;
  if(type==4 && state.locked && requested && !memcmp(requested,leaseIp,4)) {state.declined=true; state.acked=false; return 0;}
  if(type==7 && state.locked) {state.acked=false; return 0;}
  if(type!=1 && type!=3) return 0;
  if(type==1 && memcmp(in+12,zero,4)) return 0;
  if(type==3 && !requested && !memcmp(in+12,zero,4)) return 0;
  if(!state.locked){memcpy(state.mac,in+28,6);state.locked=true;}
  uint8_t reply=2;
  if(type==3){
    const uint8_t* target=requested?requested:in+12;
    reply=memcmp(target,leaseIp,4)?6:5;
  }
  memset(out,0,300); out[0]=2; out[1]=1; out[2]=6;
  memcpy(out+4,in+4,4); memcpy(out+10,in+10,2); memcpy(out+28,in+28,16);
  if(reply!=6){memcpy(out+16,leaseIp,4); if(reply==5) memcpy(out+12,in+12,4);}
  memcpy(out+236,cookie,4); size_t p=240;
  out[p++]=53;out[p++]=1;out[p++]=reply;
  out[p++]=54;out[p++]=4;memcpy(out+p,serverIp,4);p+=4;
  if(reply!=6){
    out[p++]=51;out[p++]=4;memcpy(out+p,leaseSeconds,4);p+=4;
    out[p++]=1;out[p++]=4;memcpy(out+p,mask,4);p+=4;
  }
  out[p++]=255;
  return reply;
}
}
