#include "inspect.hlsl"
float trunk(float3 p){
    return length(material(p))-stemRadius-envelope(p);
}
// One pixel per limb. Locate the exit from the unbranched stem first.
float4 cutPS(float4 pos:SV_Position):SV_Target {
    int id=int(pos.x);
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
float capRange(){return wearOn*wearDepth+(detailView<=2?peelLimit():0);}
float4 detailPS(float4 pos:SV_Position):SV_Target {
    float2 q=((pos.xy/size-.5)/detailZoom+float2(panX,panY))*float2(1,-1);
    float2 xy=q*30*max(.62,scaleXY);
    float age, loss=0,base=0,fibre=.5,crack=-1000;
    if(detailView==7){
        float3 p=float3(1.95*stemRadius+3,xy.x,z+xy.y);
        if(p.z<0 || p.z>stemLength)discard;
        float outside=p.x,inside=-1e4;
        [loop] for(int j=0;j<90;j++){
            float r=growth(p,length(material(p)),0,0).mask-stemRadius;
            if(abs(r)<.00003 || p.x < -stemRadius*1.8)break;
            if(r>0)outside=p.x;else inside=p.x;
            p.x=inside>-1e3 ? (inside+outside)*.5 : p.x-clamp(.68*r,.105,5);
        }
        float2 uv=material(p);
        Growth g=growth(p,length(uv),0,0);
        if(abs(g.mask-stemRadius)>.025)discard;
        age=g.age;
        base=p.x;
        loss=wallDepthAndStrength(p,uv,g,fibre);
        crack=splitField(uv,p.z);
        if(min(p.z,stemLength-p.z)<peelLoss(uv,p.z))crack=1;
    }else if(detailView<=2){
        float h=detailView==1?stemLength:0;
        float3 face=float3(centre(h)+xy,h);
        float2 uv=material(face);
        age=length(uv);
        if(age>stemRadius+envelope(face))discard;
        loss=endDepth(age);
        fibre=resistance*.94*hardness(ringPhase(age));
        loss+=peelLoss(uv,h);fibre=.52*fibre+.48*(1-vulnerability(uv,h));crack=splitField(uv,h);
    }else{
        int id=clamp(int(detailView)-3,0,3);
        float r=roots[id].w;
        float2 local=q*stubSpan(id);
        float3 axis=limbs[id].xyz;
        float3 n=cuts[id].xyz;
        float3 U=normalize(float3(-n.y,n.x,0));
        float3 v=axis*cuts[id].w+local.x*U+local.y*cross(n,U);
        float3 face=roots[id].xyz+v;
        float radial=length(v-axis*dot(v,axis));
        if(trunk(face)<0 || !inSpan(face))discard;
        age=stemRadius-r+radial;
        if(growth(face,length(material(face)),0,0).age>stemRadius+envelope(face))discard;
        loss=endDepth(age);
        fibre=resistance*.94*hardness(ringPhase(age));
        crack=splitField(material(face),face.z);
    }
    return float4(base,loss,age,crack>0?-1-crack:fibre);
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
        float t=saturate(v.y/max(.001,detailView==7?weatherDepth*sideWear+.32*wearDepth+pitDepth:capRange()));
        return float4(.94-.83*t,.94-.83*t,.94-.83*t,1);
    }
    float s=(displayMode==1 && pos.x<size*.5)?0:1;
    float span=30*max(.62,scaleXY);
    if(detailView>=3 && detailView<=6)span=stubSpan(int(detailView)-3);
    float mm=span/(size*detailZoom);
    float centreH=v.x-s*v.y;
    float dx=heightAt(c+int2(1,0),v,s)-heightAt(c-int2(1,0),v,s);
    float dy=heightAt(c+int2(0,1),v,s)-heightAt(c-int2(0,1),v,s);
    float3 n=normalize(float3(-dx,dy,(detailView<=2?3.2:2)*mm));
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
    if(cover<0 || (side && growth(p,r,0,0).mask<stemRadius-.35))return 0;
    float weak=0, mismatch=0;
    [unroll]for(int i=-2;i<=2;i++){
        float z0=clamp(h+.87*i,0,stemLength);
        float2 t=.42*float2(-dir.y,dir.x);float3 w=float3(vulnerability(dir*r-t,z0),vulnerability(dir*r,z0),vulnerability(dir*r+t,z0));
        weak+=.2*vulnerability(dir*r,z0);
        mismatch+=.2*max(0,w.y-.5*(w.x+w.z));
    }
    float soft=1-resistance*hardness(ringPhase(r));
    float edge=exp(-cover/1.4)+exp(-min(h,stemLength-h)/2);
    float load=strain*(.45+.48*edge+.7*mismatch+.32*soft);
    float toughness=1.28-.7*weak-.22*soft;
    return float4(a,r,h,max(0,(load/toughness-1)*.52));
}

// Two square charts, each texel a column parallel to L. R stores extra
// loss, G wall clearance, B initial ring relief, A open crack at the current front.
float4 peelPS(float4 pos:SV_Position):SV_Target{
    int2 c=int2(pos.xy);
    float2 uv=(float2(pos.x,fmod(pos.y,atlasSize))/atlasSize-.5)*atlasSpan;
    float h=c.y>=atlasSize?stemLength:0;
    float r=length(uv);
    if(iteration==0){
        float3 p=float3(centre(h),h);
        float theta=radians(twist)*(h/stemLength-.5);
        float2 cs=float2(cos(theta),sin(theta));
        [loop]for(int j=0;j<5;j++){
            float2 d=(uv-material(p))*float2(1.07,.93);
            p.xy+=.85*(d.x*cs+d.y*float2(-cs.y,cs.x));
        }
        float gap=stemRadius+envelope(p)-r;
        float initial=endDepth(r);
        return float4(0,gap,initial,splitField(uv,h+(h==0?initial:-initial))>0?1:0);
    }
    float4 v=peeled.Load(int3(c,0));
    float depth=v.x+v.z;
    float signZ=h==0?1:-1;
    float front=h+signZ*depth;
    // Estimate the blocked sky angle in eight azimuths. A void along
    // a ray leaves its near horizon open, but the far wall can still block it.
    float occlusion=0,proud=0,nearDelta=0,missing=0;
    [unroll]for(int i=0;i<8;i++){
        int2 d=int2(i%2==0?1:0,i%2==0?0:1)*(i%4<2?1:-1);
        if(i>=4)d+=int2(-d.y,d.x);
        float horizon=0,drop=0;
        [unroll]for(int j=0;j<4;j++){
            int stride=int(atlasSize/384)*(1<<(j*2));
            int2 at=c+d*stride;
            if(any(at<0)||at.x>=atlasSize||at.y>=2*atlasSize||(at.y>=atlasSize)!=(c.y>=atlasSize))continue;
            float4 n=peeled.Load(int3(at,0));
            bool empty=n.y<0 || n.w>.5;
            if(j==0 && empty)missing+=.125;
            if(empty)continue;
            float distance=length(float2(d))*stride*atlasSpan/atlasSize;
            float delta=n.x+n.z-depth;
            horizon=max(horizon,-delta/(distance+1.35*weatherDepth));
            if(j<3)drop=max(drop,delta/(distance+.1));
            if(j==0)nearDelta+=clamp(n.x-v.x,-.14,.14)/8;
        }
        occlusion+=.125*horizon*rsqrt(1+horizon*horizon);
        proud+=.125*saturate(drop);
    }
    float weakness=0,lip=0;
    [unroll]for(int j=0;j<3;j++){
        float at=front+signZ*j*.33;
        weakness+=vulnerability(uv,at)/3;
        float proximity=saturate(1+splitField(uv,at)/.48);
        lip+=proximity*proximity/3;
    }
    float sky=exp2(-shield*4.8*occlusion);
    float strip=smoothstep(.22,.85,weakness);
    // End erosion gates the sheltered face. Perimeter and crack walls
    // remain exposed to fibre wear even when the sawn face is untouched.
    float rim=1-smoothstep(0,min(2.35,.32*stemRadius),v.y);
    float face=wearOn*saturate(wearDepth/.38);
    float soft=1-resistance*hardness(ringPhase(r));
    float interior=face*(.025+.085*strip)*(.58+.42*soft);
    float exposed=rim*(.65+.24*strip)+.38*lip+.12*missing;
    float high=max(face,max(rim,lip))*proud*(.28+.58*proud);
    float rate=(interior+exposed+high)*sky;
    // Relax towards the exposure rate over several steps. A single
    // update must not invert the relative heights of neighbouring tips.
    rate=lerp(interior+exposed,rate,.32+.68*saturate(occlusion*2.2));
    float stepLoss=weatherDepth*rate*saturate(1-v.x/(.18*stemLength));
    float smoothLoss=.28*nearDelta*min(1,weatherDepth/.12);
    v.x=min(.18*stemLength,v.x+clamp(stepLoss+smoothLoss,0,1.6*weatherDepth));
    v.w=splitField(uv,h+signZ*(v.x+v.z))>0?1:0;
    return v;
}


