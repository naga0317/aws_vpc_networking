#include "minivpc/netlink_engine.hpp"
#include <arpa/inet.h>
#include <linux/if_addr.h>
#include <linux/if_link.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <net/if.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <system_error>
#include <array>
#include <limits>

namespace minivpc {
namespace {
struct ParsedCidr { in_addr address{}; std::uint8_t prefix{}; };
ParsedCidr parseCidr(const std::string& cidr) {
    const auto slash = cidr.find('/');
    if (slash == std::string::npos) throw std::invalid_argument("CIDR must include prefix length: " + cidr);
    const std::string ip = cidr.substr(0, slash);
    const std::string p = cidr.substr(slash + 1);
    if (p.empty() || p.find_first_not_of("0123456789") != std::string::npos) throw std::invalid_argument("Invalid CIDR prefix: " + cidr);
    const long prefix = std::stol(p);
    if (prefix < 0 || prefix > 32) throw std::invalid_argument("IPv4 prefix must be 0..32: " + cidr);
    ParsedCidr result; result.prefix = static_cast<std::uint8_t>(prefix);
    if (::inet_pton(AF_INET, ip.c_str(), &result.address) != 1) throw std::invalid_argument("Invalid IPv4 address: " + ip);
    return result;
}
void addAttr(nlmsghdr* n, std::size_t max, int type, const void* data, std::size_t len) {
    const std::size_t offset = NLMSG_ALIGN(n->nlmsg_len);
    const std::size_t attrLen = RTA_LENGTH(len);
    if (offset + RTA_ALIGN(attrLen) > max) throw std::runtime_error("Netlink message buffer exhausted");
    auto* attr = reinterpret_cast<rtattr*>(reinterpret_cast<char*>(n) + offset);
    attr->rta_type = static_cast<unsigned short>(type); attr->rta_len = static_cast<unsigned short>(attrLen);
    std::memcpy(RTA_DATA(attr), data, len); n->nlmsg_len = static_cast<unsigned int>(offset + RTA_ALIGN(attrLen));
}
std::string ipv4Text(const in_addr& a) { std::array<char,INET_ADDRSTRLEN> b{}; if (!::inet_ntop(AF_INET,&a,b.data(),b.size())) throw std::system_error(errno,std::generic_category(),"inet_ntop"); return b.data(); }
}
NetlinkEngine::NetlinkEngine() {
    fd_ = ::socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_ROUTE);
    if (fd_ < 0) throw std::system_error(errno,std::generic_category(),"socket NETLINK_ROUTE");
    sockaddr_nl local{}; local.nl_family = AF_NETLINK;
    if (::bind(fd_,reinterpret_cast<sockaddr*>(&local),sizeof(local)) < 0) { int e=errno; ::close(fd_); fd_=-1; throw std::system_error(e,std::generic_category(),"bind NETLINK_ROUTE"); }
}
NetlinkEngine::~NetlinkEngine(){ if(fd_>=0) ::close(fd_); }
void NetlinkEngine::validateInterfaceName(const std::string& n) { if(n.empty() || n.size() >= IFNAMSIZ || n.find('/')!=std::string::npos || n.find(' ')!=std::string::npos) throw std::invalid_argument("Invalid Linux interface name: "+n); }
void NetlinkEngine::transact(void* message, std::size_t length) {
    auto* hdr=static_cast<nlmsghdr*>(message); hdr->nlmsg_seq=++sequence_; hdr->nlmsg_flags |= NLM_F_ACK;
    sockaddr_nl kernel{}; kernel.nl_family=AF_NETLINK;
    iovec iov{message,length}; msghdr msg{}; msg.msg_name=&kernel; msg.msg_namelen=sizeof(kernel); msg.msg_iov=&iov; msg.msg_iovlen=1;
    if(::sendmsg(fd_,&msg,0)<0) throw std::system_error(errno,std::generic_category(),"sendmsg NETLINK_ROUTE");
    alignas(nlmsghdr) std::array<char,8192> response{};
    for (;;) {
        ssize_t n=::recv(fd_,response.data(),response.size(),0); if(n<0){if(errno==EINTR)continue;throw std::system_error(errno,std::generic_category(),"recv NETLINK_ROUTE");}
        for(auto* h=reinterpret_cast<nlmsghdr*>(response.data()); NLMSG_OK(h,static_cast<unsigned int>(n)); h=NLMSG_NEXT(h,n)) {
            if(h->nlmsg_seq!=sequence_) continue;
            if(h->nlmsg_type==NLMSG_ERROR){auto* e=reinterpret_cast<nlmsgerr*>(NLMSG_DATA(h));if(e->error)throw std::system_error(-e->error,std::generic_category(),"kernel rejected Netlink request");return;}
            if(h->nlmsg_type==NLMSG_DONE) return;
        }
    }
}
void NetlinkEngine::setLinkUp(const std::string& name,bool up){validateInterfaceName(name);unsigned idx=::if_nametoindex(name.c_str());if(!idx)throw std::system_error(errno?errno:ENODEV,std::generic_category(),"if_nametoindex "+name);struct {nlmsghdr h;ifinfomsg i;} req{};req.h.nlmsg_len=NLMSG_LENGTH(sizeof(ifinfomsg));req.h.nlmsg_type=RTM_NEWLINK;req.h.nlmsg_flags=NLM_F_REQUEST;req.i.ifi_family=AF_UNSPEC;req.i.ifi_index=static_cast<int>(idx);req.i.ifi_change=IFF_UP;req.i.ifi_flags=up?IFF_UP:0;transact(&req,req.h.nlmsg_len);}
void NetlinkEngine::addAddress(const std::string& name,const std::string& cidr){validateInterfaceName(name);auto c=parseCidr(cidr);unsigned idx=::if_nametoindex(name.c_str());if(!idx)throw std::system_error(ENODEV,std::generic_category(),"interface not found: "+name);struct {nlmsghdr h;ifaddrmsg a;char attrs[256];} req{};req.h.nlmsg_len=NLMSG_LENGTH(sizeof(ifaddrmsg));req.h.nlmsg_type=RTM_NEWADDR;req.h.nlmsg_flags=NLM_F_REQUEST|NLM_F_CREATE|NLM_F_EXCL;req.a.ifa_family=AF_INET;req.a.ifa_prefixlen=c.prefix;req.a.ifa_scope=RT_SCOPE_UNIVERSE;req.a.ifa_index=idx;addAttr(&req.h,sizeof(req),IFA_LOCAL,&c.address,sizeof(c.address));addAttr(&req.h,sizeof(req),IFA_ADDRESS,&c.address,sizeof(c.address));transact(&req,req.h.nlmsg_len);}
void NetlinkEngine::deleteAddress(const std::string& name,const std::string& cidr){validateInterfaceName(name);auto c=parseCidr(cidr);unsigned idx=::if_nametoindex(name.c_str());if(!idx)throw std::system_error(ENODEV,std::generic_category(),"interface not found: "+name);struct {nlmsghdr h;ifaddrmsg a;char attrs[128];} req{};req.h.nlmsg_len=NLMSG_LENGTH(sizeof(ifaddrmsg));req.h.nlmsg_type=RTM_DELADDR;req.h.nlmsg_flags=NLM_F_REQUEST;req.a.ifa_family=AF_INET;req.a.ifa_prefixlen=c.prefix;req.a.ifa_index=idx;addAttr(&req.h,sizeof(req),IFA_LOCAL,&c.address,sizeof(c.address));addAttr(&req.h,sizeof(req),IFA_ADDRESS,&c.address,sizeof(c.address));transact(&req,req.h.nlmsg_len);}
void NetlinkEngine::addRoute(const std::string& dst,const std::string& dev,const std::string& gw){validateInterfaceName(dev);auto c=parseCidr(dst);unsigned idx=::if_nametoindex(dev.c_str());if(!idx)throw std::system_error(ENODEV,std::generic_category(),"interface not found: "+dev);in_addr gateway{};if(!gw.empty()&&::inet_pton(AF_INET,gw.c_str(),&gateway)!=1)throw std::invalid_argument("Invalid gateway IPv4 address: "+gw);struct {nlmsghdr h;rtmsg r;char attrs[256];} req{};req.h.nlmsg_len=NLMSG_LENGTH(sizeof(rtmsg));req.h.nlmsg_type=RTM_NEWROUTE;req.h.nlmsg_flags=NLM_F_REQUEST|NLM_F_CREATE|NLM_F_EXCL;req.r.rtm_family=AF_INET;req.r.rtm_dst_len=c.prefix;req.r.rtm_table=RT_TABLE_MAIN;req.r.rtm_protocol=RTPROT_STATIC;req.r.rtm_scope=gw.empty()?RT_SCOPE_LINK:RT_SCOPE_UNIVERSE;req.r.rtm_type=RTN_UNICAST;if(c.prefix) addAttr(&req.h,sizeof(req),RTA_DST,&c.address,sizeof(c.address));addAttr(&req.h,sizeof(req),RTA_OIF,&idx,sizeof(idx));if(!gw.empty())addAttr(&req.h,sizeof(req),RTA_GATEWAY,&gateway,sizeof(gateway));transact(&req,req.h.nlmsg_len);}
void NetlinkEngine::deleteRoute(const std::string& dst,const std::string& dev,const std::string& gw){validateInterfaceName(dev);auto c=parseCidr(dst);unsigned idx=::if_nametoindex(dev.c_str());if(!idx)throw std::system_error(ENODEV,std::generic_category(),"interface not found: "+dev);in_addr gateway{};if(!gw.empty()&&::inet_pton(AF_INET,gw.c_str(),&gateway)!=1)throw std::invalid_argument("Invalid gateway IPv4 address: "+gw);struct {nlmsghdr h;rtmsg r;char attrs[256];} req{};req.h.nlmsg_len=NLMSG_LENGTH(sizeof(rtmsg));req.h.nlmsg_type=RTM_DELROUTE;req.h.nlmsg_flags=NLM_F_REQUEST;req.r.rtm_family=AF_INET;req.r.rtm_dst_len=c.prefix;req.r.rtm_table=RT_TABLE_MAIN;req.r.rtm_type=RTN_UNICAST;if(c.prefix)addAttr(&req.h,sizeof(req),RTA_DST,&c.address,sizeof(c.address));addAttr(&req.h,sizeof(req),RTA_OIF,&idx,sizeof(idx));if(!gw.empty())addAttr(&req.h,sizeof(req),RTA_GATEWAY,&gateway,sizeof(gateway));transact(&req,req.h.nlmsg_len);}
std::vector<RouteInfo> NetlinkEngine::routes(){struct {nlmsghdr h;rtmsg r;} req{};req.h.nlmsg_len=NLMSG_LENGTH(sizeof(rtmsg));req.h.nlmsg_type=RTM_GETROUTE;req.h.nlmsg_flags=NLM_F_REQUEST|NLM_F_DUMP;req.r.rtm_family=AF_INET;req.h.nlmsg_seq=++sequence_;sockaddr_nl kernel{};kernel.nl_family=AF_NETLINK;iovec iov{&req,req.h.nlmsg_len};msghdr msg{};msg.msg_name=&kernel;msg.msg_namelen=sizeof(kernel);msg.msg_iov=&iov;msg.msg_iovlen=1;if(::sendmsg(fd_,&msg,0)<0)throw std::system_error(errno,std::generic_category(),"send route dump");std::vector<RouteInfo> out;alignas(nlmsghdr)std::array<char,32768> buf{};bool done=false;while(!done){ssize_t n=::recv(fd_,buf.data(),buf.size(),0);if(n<0){if(errno==EINTR)continue;throw std::system_error(errno,std::generic_category(),"receive route dump");}for(auto*h=reinterpret_cast<nlmsghdr*>(buf.data());NLMSG_OK(h,static_cast<unsigned int>(n));h=NLMSG_NEXT(h,n)){if(h->nlmsg_seq!=sequence_)continue;if(h->nlmsg_type==NLMSG_DONE){done=true;break;}if(h->nlmsg_type==NLMSG_ERROR){auto*e=reinterpret_cast<nlmsgerr*>(NLMSG_DATA(h));if(e->error)throw std::system_error(-e->error,std::generic_category(),"route dump failed");done=true;break;}if(h->nlmsg_type!=RTM_NEWROUTE)continue;auto*r=reinterpret_cast<rtmsg*>(NLMSG_DATA(h));if(r->rtm_family!=AF_INET)continue;RouteInfo ri;ri.table=r->rtm_table;ri.protocol=r->rtm_protocol;in_addr d{};d.s_addr=0;int len=static_cast<int>(RTM_PAYLOAD(h));for(auto*a=RTM_RTA(r);RTA_OK(a,len);a=RTA_NEXT(a,len)){if(a->rta_type==RTA_DST&&RTA_PAYLOAD(a)>=sizeof(d))std::memcpy(&d,RTA_DATA(a),sizeof(d));else if(a->rta_type==RTA_GATEWAY&&RTA_PAYLOAD(a)>=sizeof(d)){in_addr g{};std::memcpy(&g,RTA_DATA(a),sizeof(g));ri.gateway=ipv4Text(g);}else if(a->rta_type==RTA_OIF&&RTA_PAYLOAD(a)>=sizeof(int)){int i{};std::memcpy(&i,RTA_DATA(a),sizeof(i));char name[IFNAMSIZ]{};if(::if_indextoname(static_cast<unsigned>(i),name))ri.device=name;}}ri.destination=ipv4Text(d)+"/"+std::to_string(r->rtm_dst_len);out.push_back(std::move(ri));}}return out;}
}
