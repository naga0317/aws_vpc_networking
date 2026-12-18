#include "minivpc/control_plane.hpp"
#include "minivpc/network_manager.hpp"
#include "minivpc/netlink_engine.hpp"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

static std::string dbPath(){ if(const char* p=std::getenv("MINIVPC_DB")) return p; const char* h=std::getenv("HOME"); std::filesystem::path d=(h?h:"/tmp"); d/=".local/share/minivpc"; std::filesystem::create_directories(d); return (d/"state.db").string(); }
static void usage(const char* p){
 std::cout << "MiniVPC - multi-tenant Linux VPC control-plane prototype\n\n"
 << "Usage: "<<p<<" <command> [arguments]\n\n"
 << "State/control-plane commands:\n"
 << "  init\n  tenant create <name> | tenant list\n"
 << "  vpc create <tenant> <name> <cidr> | vpc list <tenant>\n"
 << "  subnet create <tenant> <vpc> <name> <cidr> <public|private>\n  subnet list <tenant> <vpc>\n"
 << "  ipam allocate <tenant> <vpc> <subnet> <owner>\n"
 << "  route add <tenant> <vpc> <subnet> <destination-cidr> <target>\n  route list <tenant> <vpc> <subnet>\n"
 << "  sg create <tenant> <vpc> <name>\n  sg rule <tenant> <group> <ingress|egress> <tcp|udp|icmp|all> <port> <cidr>\n  sg list <tenant>\n\n"
 << "Native Netlink commands (requires root for changes):\n"
 << "  netlink link-up <interface> | link-down <interface>\n"
 << "  netlink addr-add <interface> <IPv4/prefix> | addr-del <interface> <IPv4/prefix>\n"
 << "  netlink route-add <CIDR> <interface> [gateway] | route-del <CIDR> <interface> [gateway]\n"
 << "  netlink route-list\n\n"
 << "Linux dataplane lab commands (requires root):\n"
 << "  lab setup | lab status | lab test | lab cleanup\n\n"
 << "Database: $MINIVPC_DB or ~/.local/share/minivpc/state.db\n";
}
int main(int argc,char** argv){
 if(argc<2){usage(argv[0]);return 2;} std::string c=argv[1]; if(c=="--help"||c=="-h"){usage(argv[0]);return 0;}
 try {
  minivpc::ControlPlane cp(dbPath()); cp.init();
  auto need=[&](int n){if(argc!=n){usage(argv[0]);throw std::runtime_error("Incorrect number of arguments");}};
  if(c=="init"){need(2);}
  else if(c=="tenant"){if(argc==3&&std::string(argv[2])=="list")cp.listTenants();else if(argc==4&&std::string(argv[2])=="create")cp.createTenant(argv[3]);else{usage(argv[0]);return 2;}}
  else if(c=="vpc"){if(argc==4&&std::string(argv[2])=="list")cp.listVpcs(argv[3]);else if(argc==6&&std::string(argv[2])=="create")cp.createVpc(argv[3],argv[4],argv[5]);else{usage(argv[0]);return 2;}}
  else if(c=="subnet"){if(argc==5&&std::string(argv[2])=="list")cp.listSubnets(argv[3],argv[4]);else if(argc==8&&std::string(argv[2])=="create")cp.createSubnet(argv[3],argv[4],argv[5],argv[6],argv[7]);else{usage(argv[0]);return 2;}}
  else if(c=="ipam"){need(7);if(std::string(argv[2])!="allocate")throw std::runtime_error("Expected ipam allocate");cp.allocateIp(argv[3],argv[4],argv[5],argv[6]);}
  else if(c=="route"){if(argc==6&&std::string(argv[2])=="list")cp.listRoutes(argv[3],argv[4],argv[5]);else if(argc==8&&std::string(argv[2])=="add")cp.addRoute(argv[3],argv[4],argv[5],argv[6],argv[7]);else{usage(argv[0]);return 2;}}
  else if(c=="sg"){if(argc==6&&std::string(argv[2])=="create")cp.createSecurityGroup(argv[3],argv[4],argv[5]);else if(argc==9&&std::string(argv[2])=="rule")cp.addSecurityRule(argv[3],argv[4],argv[5],argv[6],std::stoi(argv[7]),argv[8]);else if(argc==4&&std::string(argv[2])=="list")cp.listSecurityGroups(argv[3]);else{usage(argv[0]);return 2;}}
  else if(c=="netlink"){
   minivpc::NetlinkEngine nl;
   if(argc==4 && std::string(argv[2])=="link-up") nl.setLinkUp(argv[3],true);
   else if(argc==4 && std::string(argv[2])=="link-down") nl.setLinkUp(argv[3],false);
   else if(argc==5 && std::string(argv[2])=="addr-add") nl.addAddress(argv[3],argv[4]);
   else if(argc==5 && std::string(argv[2])=="addr-del") nl.deleteAddress(argv[3],argv[4]);
   else if((argc==5||argc==6) && std::string(argv[2])=="route-add") nl.addRoute(argv[3],argv[4],argc==6?argv[5]:"");
   else if((argc==5||argc==6) && std::string(argv[2])=="route-del") nl.deleteRoute(argv[3],argv[4],argc==6?argv[5]:"");
   else if(argc==3 && std::string(argv[2])=="route-list") { for(const auto& r:nl.routes()) std::cout<<r.destination<<" via "<<(r.gateway.empty()?"-":r.gateway)<<" dev "<<(r.device.empty()?"-":r.device)<<" table "<<r.table<<"\n"; }
   else { usage(argv[0]); return 2; }
  }
  else if(c=="lab"){if(argc!=3){usage(argv[0]);return 2;}minivpc::NetworkManager n;std::string op=argv[2];if(op=="setup")n.setup();else if(op=="status")n.status();else if(op=="test")n.testConnectivity();else if(op=="cleanup")n.cleanup();else throw std::runtime_error("Unknown lab operation: "+op);}
  else {usage(argv[0]);return 2;}
 }catch(const std::exception& e){std::cerr<<"ERROR: "<<e.what()<<"\n";return 1;} return 0;
}
