#include "thermal_model.hpp"
#include <stdexcept>
#include <iostream>
using namespace thermal_model;
void check(bool value){if(!value)throw std::runtime_error("Thermal safety policy failed");}
int main(){
 check(safety_period_ms==1000&&max_sample_age_ms==2000);
 check(!valid_temperature(0)&&valid_temperature(1)&&valid_temperature(74)&&!valid_temperature(75)&&!valid_temperature(86));
 check(valid_temperature(64,start_limit_c)&&!valid_temperature(65,start_limit_c));
 check(fresh(1000,1000)&&fresh(3000,1000)&&!fresh(3001,1000)&&!fresh(999,1000));
 check(!write_due(70,70,true)&&!write_due(70,70,false));
 check(write_due(72,70,false)&&write_due(72,70,true));
 check(!write_due(68,70,false)&&write_due(68,70,true));
 Control c{compile(default_curve(),2),2};auto accepted=c.sample(60);check(accepted==70);
 auto desired=c.sample(50);check(desired<accepted&&!write_due(desired,accepted,false));c.last=accepted;
 check(c.sample(59)==accepted);
 check(c.sample(70)>accepted);
 std::cout<<"Thermal safety: initial/stop limits, invalid samples, age, changed-only writes and immediate rises\n";
}
