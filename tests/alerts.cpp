#include "dashboard.hpp"
#include <cassert>
int main(){Dashboard d;d.all={{"light.a","Light","unavailable",""},{"sensor.b","Battery","10","%","battery"},{"binary_sensor.c","Door","on","","door"},{"sensor.d","Diagnostic","1",""},{"switch.e","Switch","off",""}};assert(activeAlerts(d.all).size()==3);d.tab=Everything;assert(d.select().size()==2);d.tab=Favorites;d.fav={"sensor.d","switch.e"};assert(d.select().size()==1);}
