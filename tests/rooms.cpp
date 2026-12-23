#include "dashboard.hpp"
#include <cassert>
int main(){Dashboard d;d.tab=Rooms;d.all={{"sensor.temp","Temp","20","C"},{"light.a","Light","on",""},{"switch.b","Switch","off",""}};d.all[0].area=d.all[1].area="Salón";d.all[0].floor=d.all[1].floor="Baja";auto r=d.select();assert(r.size()==2);d.room="Baja / Salón";r=d.select();assert(r.size()==1 && r[0].id=="light.a");d.room="Sin asignar / Unassigned";assert(d.select().size()==1);}
