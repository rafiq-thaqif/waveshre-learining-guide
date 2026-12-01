#pragma once
#include <Arduino.h>
#include <ETH.h>
#include <lwip/sockets.h>
#include <lwip/inet.h>
#include <atomic>
#include "training_dhcp_protocol.h"

// Experimental onboarding helper: bind BOTH receive and transmit to W5500.
// Fail closed if the interface binding is unsupported; never fall back to Wi-Fi.
class TrainingDhcp {
  int fd=-1;
  uint32_t started=0;
  std::atomic<bool> linkDropped{false};
  training_dhcp::State state;
  const char* reason="Disabled (USB opt-in required)";
public:
  bool active() const { return fd>=0; }
  bool leased() const { return state.acked; }
  const char* status() const { return reason; }
  void noteLinkDown(){linkDropped.store(true);}
  void stop(const char* why="Disabled by user"){
    if(fd>=0){lwip_close(fd);fd=-1;}
    state=training_dhcp::State{};reason=why;
  }
  bool start(){
    stop();linkDropped.store(false);
    if(!ETH.connected() || ETH.localIP()!=IPAddress(192,168,4,178) || ETH.subnetMask()!=IPAddress(255,255,254,0) || ETH.gatewayIP()!=IPAddress(0,0,0,0)){
      reason="Connect direct cable; fixed IP .178, /23 and no gateway required";return false;
    }
    String name=ETH.impl_name(); struct ifreq iface={};
    if(!name.length() || name.length()>=sizeof(iface.ifr_name)){reason="Ethernet interface unavailable";return false;}
    strlcpy(iface.ifr_name,name.c_str(),sizeof(iface.ifr_name));
    fd=lwip_socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(fd<0){reason="DHCP socket unavailable";return false;}
    int yes=1;
    if(lwip_setsockopt(fd,SOL_SOCKET,SO_BINDTODEVICE,&iface,sizeof(iface))!=0 ||
       lwip_setsockopt(fd,SOL_SOCKET,SO_BROADCAST,&yes,sizeof(yes))!=0){stop("Ethernet-only DHCP socket binding failed");return false;}
    struct sockaddr_in local={};local.sin_family=AF_INET;local.sin_port=htons(67);local.sin_addr.s_addr=htonl(INADDR_ANY);
    if(lwip_bind(fd,(struct sockaddr*)&local,sizeof(local))!=0){stop("DHCP port 67 unavailable");return false;}
    started=millis();reason="Enabled for isolated link (15 minutes)";return true;
  }
  void poll(){
    if(!active())return;
    if(linkDropped.load() || !ETH.connected() || ETH.localIP()!=IPAddress(192,168,4,178)){stop("Ethernet disconnected; enable again via USB");return;}
    if(millis()-started>=15UL*60UL*1000UL){stop("Onboarding window expired; enable again via USB");return;}
    // Bound receive buffer and work per iteration; no blocking wait.
    for(int i=0;i<4;i++){
      uint8_t in[1500],out[300];struct sockaddr_in src={};socklen_t sl=sizeof(src);
      int n=lwip_recvfrom(fd,in,sizeof(in),MSG_DONTWAIT,(struct sockaddr*)&src,&sl);
      if(n<=0)return;
      if(src.sin_port!=htons(68))continue;
      uint8_t type=training_dhcp::respond(state,in,(size_t)n,out,sizeof(out));
      if(state.declined){stop("Laptop declined address; check for duplicate IP before enabling again");return;}
      if(!type)continue;
      if(linkDropped.load() || !ETH.connected()){stop("Ethernet disconnected");return;}
      struct sockaddr_in dest={};dest.sin_family=AF_INET;dest.sin_port=htons(68);
      dest.sin_addr.s_addr=htonl(INADDR_BROADCAST);
      // A renewal with ciaddr set may be unicast to the already configured laptop.
      if(type==5 && memcmp(in+12,training_dhcp::zero,4))memcpy(&dest.sin_addr.s_addr,in+12,4);
      if(lwip_sendto(fd,out,sizeof(out),MSG_DONTWAIT,(struct sockaddr*)&dest,sizeof(dest))==(int)sizeof(out) && type==5){state.acked=true;reason="Laptop lease ACK sent (verify access in browser)";}
    }
  }
};
