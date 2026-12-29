#include "inspect.hlsl"
float trunk(float3 p){
    return length(material(p))-stemRadius-envelope(p);
}
// One pixel per limb. Locate the exit from the unbranched stem first.
float4 cutPS(float4 pos:SV_Position):SV_Target {
    int id=int(pos.x);
    if(id>=12){
        int i=id-12;
        if(i>=int(slashCount))return 0;
        float4 mark=slashes[i];
        float3 root=float3(centre(mark.z),mark.z);
        float lo=0,hi=diameter+6;
        [loop]for(int k=0;k<16;k++){
            float mid=.5*(lo+hi);
            if(trunk(root+float3(mid*mark.xy,0))<0)lo=mid;else hi=mid;
        }
        // The CPU supplies the requested depth in the first component.
        float reach=max(.32*hi,hi-anchors[i].x);
        return float4(root.xy+reach*mark.xy,anchors[i].zw);
    }
    float3 root=roots[id].xyz,axis=limbs[id].xyz;
    float lo=0,hi=(diameter+6)/length(axis.xy);
    [loop] for(int k=0;k<16;k++){
        float mid=.5*(lo+hi);
        if(trunk(root+mid*axis)<0)lo=mid;else hi=mid;
    }
    float3 p=root+hi*axis;
    float d=clamp(.24*roots[id].w,.28,1.15);
    float3 dx=float3(d,0,0),dy=dx.zxy,dz=dx.yzx;
    float3 normal=normalize(float3(trunk(p+dx)-trunk(p-dx),
                                   trunk(p+dy)-trunk(p-dy),
                                   trunk(p+dz)-trunk(p-dz)));
    // Keep an oblique cut from becoming unbounded at a grazing intersection.
    float align=dot(normal,axis);
    if(align<.48)normal=normalize(normal+axis*(.64-align));
    float reach=extension*scaleXY;
    float t=smoothstep(0,1.32*roots[id].w,reach);
    normal=normalize(lerp(normal,axis,t));
    // A small lip keeps the knot visible at the flush stop.
    return float4(normal,hi+reach+.12*scaleXY*(1-t));
}
float stubSpan(int id){
    return (2.5*roots[id].w+1.6*variation+2*abs(stockOffset))/max(.4,dot(limbs[id].xyz,cuts[id].xyz));
}
// Store height, recession, growth coordinate and density before lighting.
// The same samples can be inspected with different lights and comparisons.

// Bundles occupy a finite cross-section in material space, including at the pith.
float vulnerability(float2 uv,float h){
    // No angular coordinate. Nearby fibres share patches of finite width
    // both across and along a ring. Only longitudinal coherence is long.
    float3 q=float3(uv,h*.085)+float3(seed*.73,seed*.21,seed*.57);
    float broad=noise3(q*.89).x;
    float fine=noise3(float3(.8*q.x-.6*q.y,.6*q.x+.8*q.y,q.z)*2.12).y;
    return saturate(.47+.84*broad+.38*fine);
}
float capRange(){return wearOn*wearDepth+weatherOn*min(.18*stemLength,passes*weatherDepth*1.6);}
float4 detailPS(float4 pos:SV_Position):SV_Target {
    float2 q=((pos.xy/size-.5)/detailZoom+float2(panX,panY))*float2(1,-1);
    float2 xy=q*30*max(.62,scaleXY);
    float base=0;
    float3 face,normal;
    if(detailView==15){
        float2 axis=slashView>0?slashes[clamp(int(slashView)-1,0,23)].xy:float2(1,0);
        float2 origin=(slashView>0?centre(z):float2(0,0))+float2(-axis.y,axis.x)*xy.x;
        if(sawn>0 && slashView==0){
            axis=float2(sin(radians(sawAngle)),-cos(radians(sawAngle)));
            origin=board.xy+float2(-axis.y,axis.x)*xy.x;
        }
        float along=1.95*stemRadius+3+(sawn>0?length(board.xy):0);
        float3 p=float3(origin+axis*along,z+xy.y);
        if(p.z<0 || p.z>stemLength)discard;
        float outside=along,inside=-1e4;
        [loop] for(int j=0;j<90;j++){
            float2 uv=material(p);
            float r=stock(p,uv,growth(p,uv,0,0));
            if(abs(r)<.00003 || along < -stemRadius*1.8)break;
            if(r>0)outside=along;else inside=along;
            along=inside>-1e3 ? (inside+outside)*.5 : along-clamp(.68*r,.065,5);
            p.xy=origin+axis*along;
        }
        face=p;normal=float3(axis,0);base=along;
    }else if(detailView<=2){
        float h=detailView==1?stemLength:0;
        base=-trimDepth(xy,detailView==2);
        face=float3(centre(h)+xy,h+(detailView==1?base:-base));
        normal=float3(0,0,detailView==1?1:-1);
    }else{
        int id=clamp(int(detailView)-3,0,11);
        float2 local=q*stubSpan(id);
        float3 axis=limbs[id].xyz;
        normal=cuts[id].xyz;
        float3 U=normalize(float3(-normal.y,normal.x,0));
        face=roots[id].xyz+axis*cuts[id].w+local.x*U+local.y*cross(normal,U);
        if(trunk(face)<0 || !inSpan(face))discard;
    }
    float2 uv=material(face);
    Growth g=growth(face,uv,0,0);
    if(g.mask-stemRadius>.025 || (detailView==15 && stock(face,uv,g)>.025))discard;
    if(sawn>0 && detailView!=15 && beforePeeling(face,uv,g)>.025)discard;
    float crack=splitField(uv,face.z);
    float d=beforePeeling(face,uv,g);
    float loss=max(0,d+growthLoss(g));
    float3 pointSample=pointed()?pointField(face.xy-centre(stemLength),face.z-stemLength):float3(0,-1,0);
    bool fresh=pointSample.y>-.65;
    if(fresh || (chopped() && oldBlade(face)>-.60)){
        float allowance=fresh?finishLoss(face,g.fibres,g,pointSample.z):growthLoss(g);
        float retreat=0;
        // Project the shallow normal recession along the viewing ray.
        // On a notch lip the next visible face can be the floor.
        [loop]for(int k=0;k<48;k++){
            float r=(fresh?blade(face-normal*retreat):oldBlade(face-normal*retreat))+allowance;
            if(r<.0005)break;
            retreat+=r;
        }
        if((fresh?blade(face-normal*retreat):oldBlade(face-normal*retreat))+allowance>.002){
            float lo=retreat,hi=retreat+16;
            if((fresh?blade(face-normal*hi):oldBlade(face-normal*hi))+allowance>0)discard;
            [loop]for(int j=0;j<14;j++){
                float mid=(lo+hi)*.5;
                if((fresh?blade(face-normal*mid):oldBlade(face-normal*mid))+allowance>0)lo=mid;else hi=mid;
            }
            retreat=hi;
        }
        loss=max(loss,retreat);
    }
    float fibre=growthHardness(g);
    if(aging()){
        // Project the same 3D front that drives extraction. A ray can pass
        // through a missing lip and hit the floor of a deeper recess.
        float t=0,previous=0;
        float2 hit=voxel(face);
        [loop]for(int j=0;j<180 && hit.x>.001;j++){
            previous=t;
            t+=max(.08,.84*hit.x)*voxelPitch;
            hit=voxel(face-normal*t);
        }
        if(hit.x>.01 || t>min(40,.45*stemLength))discard;
        if(t>0){
            [unroll]for(int refine=0;refine<7;refine++){
                float mid=.5*(previous+t);
                if(voxel(face-normal*mid).x>0)previous=mid;else t=mid;
            }
        }
        loss=max(loss,t);
        if(!fresh || t>loss-.001)fibre=saturate(1.17-hit.y);
    }
    return float4(base,loss,g.age,crack>0?-1-crack:fibre);
}

Texture2D<float4> samples:register(t1);
float heightAt(int2 c,float4 centreValue,float scale){
    float4 v=samples.Load(int3(clamp(c,0,int(size)-1),0));
    if(v.z<0)v=centreValue;
    return v.x-scale*v.y;
}
float4 shadePS(float4 pos:SV_Position):SV_Target {
    int2 c=int2(pos.xy);
    float4 v=samples.Load(int3(c,0));
    if(v.z<0)return float4(.86,.86,.86,1);
    if(v.w<0 && (displayMode!=1 || pos.x>=size*.5)){
        float wall=.075+.18*exp(9*(1+v.w));
        if(propagation>=.995 && v.w < -1.08)wall=.86;
        return float4(wall,wall,wall,1);
    }
    if(displayMode==3)return float4(.1+.78*v.www,1);
    if(displayMode==2){
        float t=saturate(v.y/max(.001,detailView==15?weatherDepth*sideWear+.32*wearDepth+pitDepth:capRange()));
        return float4(.94-.83*t,.94-.83*t,.94-.83*t,1);
    }
    float s=(displayMode==1 && pos.x<size*.5)?0:1;
    float span=30*max(.62,scaleXY);
    if(detailView>=3 && detailView<=14)span=stubSpan(int(detailView)-3);
    float mm=span/(size*detailZoom);
    float centreH=v.x-s*v.y;
    // Keep the normal footprint tied to the physical simulation pitch.
    int stride=aging() && s>0?clamp(int(round(.40*voxelPitch/mm)),1,20):1;
    float dx=heightAt(c+int2(stride,0),v,s)-heightAt(c-int2(stride,0),v,s);
    float dy=heightAt(c+int2(0,stride),v,s)-heightAt(c-int2(0,stride),v,s);
    float3 n=normalize(float3(-dx,dy,(detailView<=2?3.2:2)*mm*stride));
    float3 light=normalize(float3(-.84,.51,.64));
    float diffuse=saturate(dot(n,light));
    float spec=pow(saturate(dot(n,normalize(light+float3(0,0,1)))),22);
    float3 pigment=.77;
    float occ=0;
    [unroll]for(int j=1;j<=16;j*=2){
        float rise=heightAt(c+int2(-2*j,-j),v,s)-centreH;
        occ=max(occ,saturate(rise/(2.24*mm*j)-.54));
    }
    float3 lit=pigment*(.39+.81*diffuse)*(1-.26*occ)+.075*spec;
    return float4(lit,1);
}



// Stratify candidate searches across end grain and exposed side fibres.
// A restrained shrinkage proxy compares adjacent bundles along a short run.
float4 faultPS(float4 pos:SV_Position):SV_Target {
    int k=int(pos.y);
    float3 rnd=frac(sin(dot(float3(pos.xy,seed),float3(33.17,4.23,11.1))+float3(0,2,5))*1483.3);
    float a=radians(splitAngle+137.508*k+96*(rnd.x-.5));
    float2 dir=float2(cos(a),sin(a));
    bool side=(k&1)==1;
    float h=side?stemLength*(.06+.88*rnd.y):((k==2)!=(splitBase>0)?0:stemLength);
    float r=stemRadius*(side?1:.45+.54*sqrt(rnd.y));
    // Invert the stem chart to measure distance to the actual drifting wall.
    float3 p=float3(centre(h),h);
    float theta=radians(twist)*(h/stemLength-.5);
    float2 cs=float2(cos(theta),sin(theta));
    [loop]for(int j=0;j<6;j++){
        float2 delta=(r*dir-material(p))*float2(1.07,.93);
        p.xy+=.85*(delta.x*cs+delta.y*float2(-cs.y,cs.x));
        if(side)r=stemRadius+envelope(p)-.08;
    }
    float cover=stemRadius+envelope(p)-r;
    if(cover<0 || (side && growth(p,float2(r,0),0,0).mask<stemRadius-.35))return 0;
    float weak=0, mismatch=0;
    [unroll]for(int i=-2;i<=2;i++){
        float z0=clamp(h+.87*i,0,stemLength);
        float2 t=.42*float2(-dir.y,dir.x);float3 w=float3(vulnerability(dir*r-t,z0),vulnerability(dir*r,z0),vulnerability(dir*r+t,z0));
        weak+=.2*vulnerability(dir*r,z0);
        mismatch+=.2*max(0,w.y-.5*(w.x+w.z));
    }
    float soft=1-resistance*hardness(r);
    float edge=exp(-cover/1.4)+exp(-min(h,stemLength-h)/2);
    float load=strain*(.45+.48*edge+.7*mismatch+.32*soft);
    float toughness=1.28-.7*weak-.22*soft;
    return float4(a,r,h,max(0,(load/toughness-1)*.52));
}

