#include "cat_controller.h"
#include <cstdio>
int main(){
cat::CatController c(500,500,.78);c.setBounds(1920,1080); c.pointerMove(500,500,1000);
for(int i=1;i<2400;i++){
double now=1000+i*25;
auto f=c.update(.025,now);
if(i>=1800 && c.sleeping() && c.motionTier()==2){printf("sleep %f\n",now);c.pointerMove(1300,540,now+60000);for(int j=0;j<60;j++)c.update(.016,now+60000+j*16);printf("awake %d\n",!c.sleeping());return c.sleeping();}
}
return 1;}
