#include "minivpc/control_plane.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>
#include <unistd.h>
int main(){
 const auto path=(std::filesystem::temp_directory_path()/("minivpc-test-"+std::to_string(getpid())+".db")).string();
 std::filesystem::remove(path);
 try {
  minivpc::ControlPlane cp(path); cp.init();
  cp.createTenant("tenant-a");
  cp.createVpc("tenant-a","production","10.20.0.0/16");
  cp.createSubnet("tenant-a","production","public","10.20.1.0/24","public");
  cp.createSubnet("tenant-a","production","private","10.20.2.0/24","private");
  cp.allocateIp("tenant-a","production","public","web-01");
  cp.addRoute("tenant-a","production","private","0.0.0.0/0","nat-gateway");
  cp.createSecurityGroup("tenant-a","production","web-sg");
  cp.addSecurityRule("tenant-a","web-sg","ingress","tcp",443,"0.0.0.0/0");
 } catch(const std::exception& e){ std::cerr<<e.what()<<"\n"; std::filesystem::remove(path); return 1; }
 std::filesystem::remove(path); std::filesystem::remove(path+"-wal"); std::filesystem::remove(path+"-shm");
 std::cout<<"PASS: tenant/VPC/subnet/IPAM/route/security-group workflow\n";
}
