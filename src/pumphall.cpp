#include "world.hpp"
namespace dc {
// Set dressing follows three functional systems: the north exhaust, travelling service
// crane and the pressure-return circuit. Routes and gameplay volumes belong to World.
void World::dressPumpHall() {
    const V graphite{.075f,.083f,.087f}, sea{.105f,.205f,.201f}, oxide{.35f,.117f,.047f},
        primer{.48f,.37f,.19f}, nickel{.36f,.37f,.32f}, ivory{.85f,.76f,.56f}, bulb{1,.48f,.16f};
    auto prop=[&](Mesh m,V p,V sz,V c,int mat=Paint,Frame f={},float glow=0.f){
        scenery.push_back(part(m,p,sz,c,mat,glow,f));};
    auto box=[&](V p,V sz,V c,int mat=Paint){prop(Mesh::Box,p,sz,c,mat);};
    auto rod=[&](V a,V b,float r,V c,int mat=Steel){prop(Mesh::Tube,(a+b)*.5f,{2*r,2*r,len(b-a)},c,mat,axes(b-a));};
    auto beam=[&](V a,V b,float w,float h,V c){prop(Mesh::Box,(a+b)*.5f,{w,h,len(b-a)},c,Paint,axes(b-a));};
    auto print=[&](V p,const char* str,float h,Frame f,V c){for(int k=0;str[k];k++)if(str[k]!=' ')
        scenery.push_back(part(Mesh::Box,p+f.r*(k*h*.43f),{h*.81f,h,.012f},c,Letter,.035f,f,(float)str[k]));};
    auto point=[&](V p,V c,float radius,float power){lights.push_back({{p,radius},{c,power},{{0,-1,0},-1}});};
    auto cable=[&](V a,V b,float sag,float radius,V c){V last=a;for(int n=1;n<=18;n++){float t=n/18.f;
        V q=lerp(a,b,t)-V{0,4*t*(1-t)*sag,0};rod(last,q,radius,c,Rubber);last=q;}};
    // Crown of the drainage hall: recessed induction rotor inside a salt-worn bell mouth.
    V fan{1.4f,10.15f,25};box(fan+V{0,.2f,1.6f},{13.4f,12.3f,2.6f},sea);
    for(int s:{-1,1}){
        box(fan+V{s*6.28f,0,.12f},{.65f,12.4f,.8f},oxide);
        beam(fan+V{s*6.f,5.84f,0},fan+V{s*1.8f,5.84f,-.8f},.31f,.36f,nickel);
        box(fan+V{s*5.42f,1.5f,0},{.52f,7.3f,.35f},graphite);
    }
    prop(Mesh::Tube,fan,{10.4f,10.4f,1.03f},graphite);
    prop(Mesh::Diffuser,fan+V{0,0,-1.34f},{11.14f,11.14f,2.58f},oxide,Enamel);
    prop(Mesh::Diffuser,fan+V{0,0,-2.47f},{10.65f,10.65f,.39f},nickel,Steel);
    for(int n=0;n<40;n++){float a=2*pi*n/40;V d{std::sin(a),std::cos(a),0};
        prop(Mesh::Tube,fan+d*5.04f+V{0,0,-2.69f},{.16f,.16f,.095f},graphite);
        if(n%5==0){V tip=fan+d*4.69f;beam(fan+d*.98f+V{0,0,-2.64f},tip+V{0,0,-2.62f},.088f,.139f,graphite);}}
    for(float d:{5.47f,7.48f})prop(Mesh::GuardHoop,fan+V{0,0,-2.59f},{d,d,.066f},graphite);
    print(fan+V{-4.98f,5.23f,-.1f},"TIDEWORKS   /   INDUCTION 03",.65f,{},ivory);
    // Parallel crane girders with a stopped trolley, reeving lines and hanging load block.
    for(float z:{6.5f,8.55f}){
        for(float y:{12.4f,14.1f}){box({-.9f,y,z},{39.5f,.22f,.65f},oxide);}
        for(int i=0;i<12;i++){float x=-20.3f+i*3.2f;beam({x,12.4f,z},{x+1.6f,14.1f,z},.19f,.20f,primer);
            beam({x+1.6f,14.1f,z},{x+3.2f,12.4f,z},.19f,.20f,primer);}
        rod({-20,14.92f,z},{18.4f,14.92f,z},.046f,graphite);
        for(int j=0;j<13;j++)rod({-19+j*3.f,14.2f,z},{-19+j*3.f,14.94f,z},.038f,graphite);
    }
    for(int s:{-1,1})for(float z:{6.5f,8.55f}){
        beam({s*19.4f,3.12f,z},{s*18.5f,12.5f,z},.78f,.71f,sea);
        beam({s*18.8f,9.2f,z},{s*15.3f,12.4f,z},.38f,.31f,oxide);}
    box({-7.8f,13.9f,7.5f},{4.8f,.47f,3.54f},graphite);
    prop(Mesh::Casting,{-7.8f,14.6f,7.5f},{3.6f,1.37f,1.64f},primer);
    box({-4.9f,12.9f,7.5f},{1.33f,1.91f,1.9f},sea);box({-4.9f,13.13f,6.52f},{1.06f,.85f,.07f},graphite);
    for(float x:{-8.4f,-7.3f}){rod({x,13.7f,7.4f},{x,7.85f,7.4f},.037f,graphite);prop(Mesh::Tube,{x,7.77f,7.4f},{.55f,.55f,.33f},graphite);}
    prop(Mesh::Casting,{-7.85f,7.62f,7.4f},{1.73f,.62f,.48f},primer);
    prop(Mesh::Ring,{-7.85f,7.08f,7.4f},{.62f,.79f,.20f},graphite);
    box({3.8f,13.28f,6.27f},{7.4f,1.13f,.29f},oxide);print({.4f,13.28f,6.10f},"TIDEWORKS / 18 T",.89f,{},ivory);
    // Service bellies: flanged elbows, isolation handwheels and instrument heads
    // on the existing waist-high exchangers, rather than extra obstacles in the lane.
    for(int s:{-1,1}){
        V p{s*5.3f,0,0};
        if(s<0){
            box(p+V{0,.21f,0},{2.48f,.42f,3.62f},graphite,Concrete);
            for(float z:{-1.15f,1.12f}){prop(Mesh::Plate,p+V{0,.64f,z},{2.05f,.53f,.38f},sea);}
            prop(Mesh::Casting,p+V{0,1.78f,.01f},{2.20f,2.16f,3.38f},sea,Enamel);
            prop(Mesh::Volute,p+V{-.10f,1.64f,-1.46f},{2.8f,2.8f,1.08f},sea,Enamel);
            prop(Mesh::Diffuser,p+V{-.10f,1.64f,-1.91f},{1.57f,1.57f,.50f},oxide,Enamel);
            prop(Mesh::Horn,p+V{-.10f,1.64f,-1.94f},{.91f,.91f,.58f},graphite,Steel,rotation(pi));
            rod(p+V{.84f,1.67f,-1.43f},p+V{.84f,2.82f,-1.43f},.42f,sea);
            rod(p+V{.84f,2.71f,-1.43f},p+V{.84f,2.86f,-1.43f},.53f,nickel);
            for(int j=0;j<10;j++){float a=2*pi*j/10;
                prop(Mesh::Tube,p+V{.96f*std::cos(a),1.8f+.96f*std::sin(a),-1.78f},{.104f,.104f,.11f},nickel);}
            prop(Mesh::Plate,p+V{-.52f,2.80f,.53f},{.96f,.66f,1.46f},sea);
            for(int j=0;j<12;j++){float a=j*pi/11;V d{std::cos(a)*1.04f,.99f*std::sin(a),0};
                rod(p+d+V{0,1.8f,-.98f},p+d+V{0,1.8f,1.09f},.053f,graphite);}
            // Discharge line with two continuous quarter bends instead of intersecting cylinders.
            V last=p+V{0,2.7f,.72f};rod(last,last+V{0,.55f,0},.215f,oxide);last.y+=.55f;
            for(int j=1;j<=10;j++){float a=j*pi/20;V v=p+V{.46f*(1-std::cos(a)),3.25f+.46f*std::sin(a),.72f};rod(last,v,.215f,oxide);last=v;}
            rod(last,last+V{.63f,0,0},.215f,oxide);rod(last+V{.50f,0,0},last+V{.58f,0,0},.30f,nickel);
            box(p+V{0,.46f,-1.83f},{1.12f,.41f,.04f},sea);print(p+V{-.45f,.47f,-1.86f},"P-01",.38f,{},ivory);
            continue;
        }
        for(int j:{-1,1}){
            V q=p+V{0,0,j*.84f};prop(Mesh::Ball,q+V{0,3.46f,0},{2.08f,.62f,2.08f},sea);
            rod(q+V{0,3.55f,0},q+V{0,4.08f,0},.28f,oxide);
            rod(q+V{0,3.86f,0},q+V{0,3.96f,0},.39f,nickel);
            for(int k=0;k<8;k++){float a=k*pi/4;prop(Mesh::Tube,q+V{.32f*std::sin(a),4,.32f*std::cos(a)},{.065f,.065f,.09f},graphite,Steel,axes({0,1,0}));}}
        rod(p+V{0,4,0},p+V{0,4,1.18f},.23f,oxide);rod(p+V{0,4,-.84f},p+V{0,4,0},.23f,oxide);
        for(int j=0;j<2;j++){V q=p+V{-.55f+j*1.02f,1.8f,-1.84f};
            rod(q+V{0,0,.17f},q+V{0,0,-.25f},.115f,nickel);
            prop(Mesh::Ring,q+V{0,0,-.30f},{.64f,.64f,.086f},oxide);
            for(int n=0;n<3;n++){float a=n*2*pi/3;rod(q+V{0,0,-.3f},q+V{.29f*std::cos(a),.29f*std::sin(a),-.3f},.026f,oxide);}}
        box(p+V{0,2.33f,-1.75f},{1.64f,.39f,.05f},graphite);
        print(p+V{-.73f,2.34f,-1.79f},s<0?"P-01 / IN":"P-02 / OUT",.31f,{},ivory);
    }
    // Glass-fronted dispatch office above the east gallery; warm occupied interior,
    // painted mullions, work surfaces and cabinet shadows visible behind the panes.
    box({21.9f,12.05f,-5.6f},{7,5.2f,11.3f},sea);box({18.22f,11.4f,-5.6f},{.62f,2.6f,11.9f},oxide);
    box({17.64f,14.6f,-5.6f},{2.4f,.34f,12.5f},graphite);
    for(int j=0;j<5;j++){float z=-10.2f+j*2.25f;
        box({18.07f,13.47f,z},{.18f,1.82f,2.01f},{.12f,.10f,.08f});
        prop(Mesh::Box,{17.96f,13.47f,z},{.042f,1.48f,1.87f},j%3?V{.69f,.34f,.13f}:V{.11f,.13f,.12f},Lamp,{},j%3?.87f:.15f);
        box({17.90f,13.48f,z+.27f},{.095f,1.49f,.068f},graphite);
        for(int k=0;k<3;k++)box({17.91f,14.12f-k*.15f,z},{.08f,.06f,1.87f},sea);}
    // Gantry roof, skyline pipe racks and drooping power feeders establish three depth layers.
    for(int k=0;k<3;k++){float z=18.f+k*.42f;cable({-20,12.6f,z},{20,15.7f,z+1.8f},2.7f+.16f*k,.041f,graphite);}
    for(int j=0;j<3;j++){float z=34.f+j*11.f,x=-18.f-j*7.f,h=17.f+j*4.f;
        for(int k:{-1,1}){beam({x+k*2.1f,6,z},{x+k*.89f,h,z},.44f,.46f,oxide);
            rod({x+k*.89f,h,z},{x+k*.58f,h+4,z},.12f,nickel);}
        for(int k=0;k<5;k++)beam({x-1.6f,9.f+k*1.45f,z},{x+1.4f,10.5f+k*1.45f,z},.15f,.15f,graphite);
        cable({x,h+3.8f,z},{x-7,h+7.8f,z+11},1.2f,.055f,graphite);}
    // A repair left in progress: stacked hose reels, spill drums and a folded work lamp.
    for(int j=0;j<3;j++){V p{-20.f,3.14f,-4.f+j*1.01f};
        rod(p,p+V{0,1.12f,0},.40f,j==1?oxide:sea,Paint);
        for(float h:{.09f,.41f,.79f,1.08f})rod(p+V{0,h,0},p+V{0,h+.05f,0},.42f,nickel);}
    box({-19.3f,4.34f,-1.2f},{2.8f,.14f,.98f},primer);for(int s:{-1,1})box({-19.3f+s*1.1f,3.74f,-1.2f},{.20f,1.2f,.79f},sea);
    prop(Mesh::Casting,{-19.5f,4.62f,-1.2f},{.92f,.49f,.52f},oxide);
    point({1.4f,10.4f,18.9f},{.69f,.80f,1},13,44);point({-2.9f,8.1f,22.f},bulb,9,33);
    // Twin risers carry the exhaust plenum down to the gate. The sill has a service
    // deck and the adjacent dark bays pick up the same datum, so the rotor belongs to
    // a building rather than appearing as a disc hung over the exit.
    for(int s:{-1,1}){
        V tower{1.4f+s*6.65f,9.0f,25.05f};
        box(tower,{1.25f,16.85f,2.37f},graphite);
        box(tower+V{0,0,-1.13f},{.85f,16.70f,.43f},sea);
        rod(tower+V{s*.74f,-7.9f,-.68f},tower+V{s*.74f,7.85f,-.68f},.31f,oxide);
        for(int k=0;k<7;k++){float y=-7.f+k*2.15f;
            rod(tower+V{s*.74f,y,-.68f},tower+V{s*.74f,y+.13f,-.68f},.41f,graphite);}
        box({1.4f+s*11.4f,10.84f,26.5f},{8.5f,4.35f,4.5f},s<0?oxide:sea);
        for(int j=0;j<19;j++)box({1.4f+s*11.4f-3.91f+j*.43f,10.84f,24.18f},{.085f,3.94f,.23f},graphite);
        box({1.4f+s*11.4f,13.16f,26.3f},{8.75f,.42f,4.85f},nickel);
        for(int j=0;j<3;j++){float x=1.4f+s*(8.1f+j*2.7f);
            beam({x,11.6f,24.3f},{x,13.18f,23.30f},.13f,.18f,graphite);}
    }
    box({1.4f,5.17f,23.95f},{14.8f,.27f,2.13f},graphite,Grate);
    rod({-6,6.11f,22.97f},{8.8f,6.11f,22.97f},.047f,primer);
    for(int k=0;k<10;k++){float x=-6.f+1.64f*k;rod({x,5.26f,22.97f},{x,6.14f,22.97f},.034f,graphite);}
    // Maintenance identifiers are painted on the actual cabinets, with a clear
    // reading direction on both approaches. Flush kick plates catch wet streaks.
    for(int s:{-1,1})for(int j=0;j<3;j++){
        V p=j==0?V{s*6.f,0,s*7.f}:j==1?V{s*5.f,0,-s*16.f}:V{s*17.4f,3.1f,s*3.f};
        if(j==1)continue;
        float w=j==0?3.5f:j==1?3.1f:2.6f,h=j==0?1.85f:j==1?1.26f:1.55f;
        for(int side:{-1,1}){Frame face=rotation(side<0?0:pi);V q=p+V{0,h*.42f,side*1.237f};
            prop(Mesh::Plate,q,{w*.77f,h*.53f,.074f},s<0?sea:oxide,Enamel,face);
            print(q+face.apply({-w*.32f,.014f,-.055f}),s<0?"INTAKE 01":"DRY STORES",h*.26f,face,ivory);
            for(int k:{-1,1}){V a=p+V{k*(w*.5f-.37f),h*.49f,side*1.26f};rod(a+V{0,-h*.34f,0},a+V{0,h*.38f,0},.038f,graphite);}}
    }
    // High-water witness scale and abandoned service equipment on the west wall.
    for(int j=0;j<13;j++){float y=.50f+j*.30f;box({-20.86f,y,-17.5f},{.09f,.04f,j%4==0?.85f:.38f},ivory);}
    // Coiled service hoses, each loop lies on the bench and leaves both routes clear.
    for(int j=0;j<5;j++)prop(Mesh::Ring,{-18.61f,4.48f+j*.059f,-1.23f},{.89f,.77f,.064f},graphite,Rubber,axes({0,1,0}));
    rod({15.7f,3.22f,7.1f},{15.7f,3.63f,7.1f},.22f,oxide);rod({15.7f,3.60f,7.1f},{15.7f,3.68f,7.1f},.28f,graphite);
    Frame ground{{1,0,0},{0,0,1},{0,-1,0}};
    print({-2.25f,.021f,-11.7f},"PUMP  03",1.38f,ground,{.58f,.54f,.40f});
    print({-2.38f,.020f,8.12f},"KEEP CLEAR",.96f,ground,{.57f,.49f,.33f});
    // West bypass manifold. Three elbowed lines turn down into the service deck;
    // brackets, split collars and test gauges occur only where the runs need them.
    for(int j=0;j<3;j++){float z=-5.f+j*.89f,y=7.8f-j*.58f,r=j==0?.24f:.16f,x=-20.22f+j*.10f;
        V top{x,y,z};rod(top,{x,y,8.4f},r,j==0?oxide:sea);
        for(float zz:{0.f,4.9f,7.8f}){rod({x,y,zz-.06f},{x,y,zz+.06f},r+.055f,nickel);
            if(j==0)box({-20.55f,y-.31f,zz},{1.05f,.18f,.38f},graphite);}
        V last=top;for(int k=1;k<=9;k++){float a=k*pi/18;V q{x,y-.61f*(1-std::cos(a)),z-.61f*std::sin(a)};rod(last,q,r,j?sea:oxide);last=q;}
        rod(last,{x,3.14f,last.z},r,j?sea:oxide);
        for(float yy:{3.4f,4.8f})rod({x,yy,last.z},{x,yy+.14f,last.z},r+.074f,graphite);
        prop(Mesh::Tube,{x+.27f,5.7f,last.z},{.34f,.34f,.15f},graphite,Steel,axes({1,0,0}));
        prop(Mesh::Tube,{x+.35f,5.7f,last.z},{.26f,.26f,.012f},ivory,Paint,axes({1,0,0}));
        beam({x+.366f,5.7f,last.z},{x+.366f,5.78f,last.z-.065f},.017f,.017f,graphite);}
    Frame westFace=axes({-1,0,0}),eastFace=axes({1,0,0});
    prop(Mesh::Box,{-20.71f,6.9f,3.7f},{5.75f,1.64f,.11f},sea,Enamel,westFace);
    print({-20.62f,6.97f,1.13f},"WEST / BYPASS",.86f,westFace,ivory);
    // Inspection bay, on the inner face of the east wall. Actual mullions and
    // layered instruments behind glazing make this read differently from a vent.
    for(int j=0;j<4;j++){float z=-4.8f+j*2.35f;
        box({20.72f,6.58f,z},{.18f,3.70f,2.38f},graphite);
        box({20.50f,6.58f,z-1.16f},{.60f,3.87f,.14f},sea);
        box({20.53f,8.40f,z},{.62f,.22f,2.38f},nickel);box({20.45f,4.86f,z},{.69f,.18f,2.38f},sea);
        box({20.61f,6.72f,z},{.035f,2.61f,2.00f},{.24f,.23f,.16f});
        prop(Mesh::Box,{20.46f,7.79f,z},{.12f,.065f,1.66f},{1,.63f,.32f},Lamp,{},2.3f);
        for(int k=0;k<3;k++)box({20.49f,6.65f,z-.7f+k*.60f},{.10f,1.3f,.44f},k==1?sea:graphite);
        for(int k=0;k<5;k++)prop(Mesh::Box,{20.41f,6.25f+.16f*(k%2),z-.66f+k*.26f},{.045f,.066f,.125f},
             k%3?V{.41f,.56f,.35f}:bulb,Lamp,{},.9f);
        glass.push_back(part(Mesh::Box,{20.24f,6.63f,z},{.035f,3.26f,2.17f},{.15f,.36f,.34f},Glass));}
    prop(Mesh::Box,{20.31f,9.03f,-1.18f},{9.5f,1.09f,.12f},oxide,Paint,eastFace);
    print({20.22f,9.02f,2.88f},"09 / DISPATCH",.89f,eastFace,ivory);
    // Splayed concrete corbels complete the roof's structural silhouette. The
    // central maintenance bay remains open to the crane and skylight.
    for(int s:{-1,1})for(int j=-2;j<=2;j++){
        float z=j*9.8f;Frame inward=rotation(s<0?0:pi);
        prop(Mesh::WebHaunch,{s*17.3f,7.25f,z},{9.1f,10.2f,.79f},{.36f,.36f,.32f},Concrete,inward);
        prop(Mesh::WebHaunch,{s*17.3f,7.25f,z-.427f},{8.96f,10.12f,.078f},s<0?sea:oxide,Enamel,inward);
        prop(Mesh::Diffuser,{s*13.42f,11.28f,z},{.65f,.65f,.64f},graphite,Steel,axes({0,1,0}));}
    // The surge reservoir receives the upper header. Its walkable-looking
    // annulus and helical inspection stair establish the scale beyond the fence.
    const Frame vertical=axes({0,1,0});const V centre{-9.8f,0,32.8f};
    prop(Mesh::Diffuser,centre+V{0,17,0},{9.8f,9.8f,10.8f},sea,Enamel,vertical);
    prop(Mesh::Volute,centre+V{0,21.9f,0},{10.8f,10.8f,1.85f},graphite,Steel,vertical);
    prop(Mesh::Dish,centre+V{0,22.38f,0},{9.85f,9.85f,1.56f},oxide,Paint,axes({0,-1,0}));
    rod(centre+V{0,22.69f,0},centre+V{0,25.12f,0},.49f,graphite);
    prop(Mesh::Horn,centre+V{0,25.42f,0},{1.77f,1.77f,1.03f},nickel,Steel,vertical);
    for(int j=0;j<54;j++){float a=j*.119f,b=a+.119f,y=12.9f+j*.153f;
        auto stepAt=[&](float angle,float radius,float h){return centre+V{std::cos(angle)*radius,h,std::sin(angle)*radius};};
        V rim=stepAt(a,5.17f,y);beam(stepAt(a,4.10f,y),rim,.69f,.09f,graphite);
        if(j%2==0)rod(rim,rim+V{0,1.01f,0},.040f,primer);
        rod(rim+V{0,1.02f,0},stepAt(b,5.17f,y+1.173f),.051f,primer);
        beam(rim,stepAt(b,5.17f,y+.153f),.15f,.25f,oxide);}
    for(int j=0;j<6;j++){float a=j*pi/3;V foot=centre+V{4.3f*std::cos(a),0,4.3f*std::sin(a)};
        beam(foot,centre+V{3.44f*std::cos(a),12.42f,3.44f*std::sin(a)},.73f,.87f,graphite);}
    // Sluice arches link adjacent masonry masses, sheltering actual discharge
    // galleries; paired rings recede into the facade rather than sitting flush.
    for(int k=0;k<2;k++){float x=10.5f+k*5.8f;for(int j=0;j<2;j++)
        prop(Mesh::Portal,{x,6.91f,22.88f+j*.92f},{6.08f,7.27f,1.13f},j?graphite:V{.34f,.31f,.26f},Concrete);
        for(int s:{-1,1}){box({x+s*2.82f,1.83f,23.27f},{.53f,3.69f,1.65f},graphite,Concrete);
            beam({x+s*2.79f,3.48f,22.66f},{x+s*2.79f,1.49f,22.33f},.22f,.36f,oxide);}
    }
    // East delivery spine: an overhead return physically joins the pressure
    // vessels to the dispatch-wall manifold. Cast bends rather than mitred rods
    // give it a continuous highlight against the skyline.
    constexpr float size=3.45f,r=.122f*size;V inlet{5.3f,6.74f,.84f},bend=inlet+V{.37f*size,.37f*size,0};
    V outlet=inlet+V{.74f*size,.74f*size,0};
    rod({inlet.x,3.9f,inlet.z},inlet,r,sea,Enamel);
    prop(Mesh::ReturnBend,bend,{size,size,size},sea,Enamel);
    rod(outlet,{20.75f,outlet.y,outlet.z},r,sea,Enamel);
    for(float y:{4.42f,6.52f}){rod({inlet.x,y-.076f,inlet.z},{inlet.x,y+.076f,inlet.z},r*1.29f,graphite);
        for(int k=0;k<10;k++){float a=k*2*pi/10;V d{.472f*std::cos(a),0,.472f*std::sin(a)};
            rod(V{inlet.x,y+.064f,inlet.z}+d,V{inlet.x,y+.107f,inlet.z}+d,.042f,nickel);}}
    for(float x:{8.3f,12.65f,17.1f,20.26f}){
        rod({x-.07f,outlet.y,outlet.z},{x+.07f,outlet.y,outlet.z},r*1.24f,graphite);
        if(x>12){beam({x,outlet.y-.49f,.84f},{x,outlet.y-.49f,2.21f},.24f,.23f,oxide);
            rod({x,outlet.y-.53f,2.05f},{x,11.46f,2.05f},.065f,graphite);}}
    // In the southern lock the same foundry vocabulary becomes a deep, hooded inlet.
    for(int j=0;j<3;j++){V p{-12.8f+j*5.22f,7.1f,-25.06f};Frame f=rotation(pi);
        prop(Mesh::Diffuser,p,{4.24f,4.24f,1.93f},j==1?oxide:sea,Enamel,f);
        prop(Mesh::Tube,p+V{0,0,.09f},{3.48f,3.48f,.11f},graphite);
        for(int k=-3;k<=3;k++){float x=k*.40f,h=2*std::sqrt(1.6f*1.6f-x*x);
            prop(Mesh::Bevel,p+V{x,0,.79f},{.105f,h,.184f},graphite,Steel,rotation(.32f));}}
}
}
