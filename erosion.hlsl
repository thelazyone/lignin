cbuffer Params : register(b0) {
    float z, bend, twist, irregularity;
    float pitch, band, tiltMode, overlay;
    float2 probe;
    float size, inspect;
    float angle, pivotX, rightX, rightZ;
    float count, radius, azimuth, elevation;
    float blendWidth, yaw, elevationView, trace;
    float4 roots[4]; // xyz pith position, w radius
    float4 limbs[4]; // xyz unit direction, w cut distance
    float mediumWarp, fineWarp, stemLength, diameter;
    float wearDepth, resistance, fibreVariation, patchiness;
    float showOriginal, wearOn, reserved0, reserved1;
};
#define stemRadius (diameter*.5)
#define scaleXY (diameter*.05)

// Rotate +Z about world Y. The origin of the slice is (pivotX,0,z).
float3 world(float2 q) {
    return float3(pivotX + q.x*rightX, q.y, z + q.x*rightZ);
}
float2 projectAxis(float3 d) {
    return float2(d.x*rightX+d.z*rightZ,d.y);
}
bool inSpan(float3 p) { return p.z>=0 && p.z<=stemLength; }

// Three independently hashed Perlin channels per corner. Gradients are
// signed diagonals of cube faces, blended with the quintic fade curve.
float3 noise3(float3 p) {
    int3 base=int3(floor(p));
    float3 f=frac(p),u=f*f*f*(f*(f*6-15)+10);
    float3 result=0;
    [loop] for(int i=0;i<8;i++){
        int3 corner=int3(i&1,(i>>1)&1,i>>2);
        uint3 c=asuint(base+corner);
        uint seed=c.x*0x8da6b343u ^ c.y*0xd8163841u ^ c.z*0xcb1ab31fu;
        uint3 h=seed^uint3(0x649b23a1u,0x7812d0b7u,0x9fe03465u);
        h^=h>>16; h*=0x7feb352du; h^=h>>15; h*=0x846ca68bu; h^=h>>16;
        float3 d=f-corner;
        uint3 k=h&15;
        float3 a=k<8 ? d.x : d.y;
        float3 b=k<4 ? d.y : ((k==12 || k==14) ? d.x : d.z);
        float3 w=lerp(1-u,u,float3(corner));
        result+=w.x*w.y*w.z*(((h&1)==0?a:-a)+((h&2)==0?b:-b));
    }
    return result;
}
float2 centre(float h){
    return bend*float2(sin(.054*h-1.6)+.13*sin(.14*h),.62*cos(.069*h+.2));
}

// The preimage of a fixed (u,v) is a fibre. Units are mm.
float2 material(float3 p) {
    // Independent rotations keep the two noise lattices off the slicing axes.
    float3 mPos=mul(float3x3(2,-2,1,1,2,2,-2,-1,2),p)/3;
    float3 fPos=mul(float3x3(1,2,-2,-2,2,1,2,1,2),p)/3;
    float3 move=.26*mediumWarp*noise3(mPos/3.2+float3(2.1,7.3,1.9))
               +.069*fineWarp*noise3(fPos/1.05+float3(6.7,1.3,5.2));
    p+=move*smoothstep(0,2,length(p.xy-centre(p.z)));
    float a = radians(twist)*(p.z/stemLength-.5);
    float2 d = p.xy-centre(p.z);
    float2 q = float2(dot(d,float2(cos(a),sin(a))),dot(d,float2(-sin(a),cos(a))));
    q /= float2(1.07,.93)*(1-.16*(p.z/stemLength-.5));
    float h=q.x, k=q.y, m=.042*p.z;
    q+=irregularity*float2(
        .39*(sin(.54*k+m)-sin(m))+.24*sin(.81*h+.31*k)+.065*sin(1.7*k-.65*h),
        .36*(cos(.56*h-m)-cos(m))+.18*sin(.83*k-.42*h)+.049*sin(1.85*h+.51*k));
    return q;
}
float2 deriv(float3 p,float3 delta) {
    return (material(p+delta)-material(p-delta))/.01;
}
// A branch starts growing later than the stem. Its growth coordinate
// reaches 10 at the specified radius. A separate mask clips the sawn end.
struct Growth { float age; float mask; float3 normal; float3 flow; float cut; };
Growth growth(float3 p,float stem,float3 normal,float3 flow) {
    Growth g;
    g.age=g.mask=stem;g.normal=normal;g.flow=flow;g.cut=-1000;
    [loop] for(int i=0;i<int(count);i++){
        float3 v=p-roots[i].xyz, axis=limbs[i].xyz;
        float along=dot(v,axis);
        float3 delta=v-axis*max(along,0);
        float r=length(delta);
        float age=stemRadius-roots[i].w+r;
        float width=blendWidth*scaleXY;
        float w=saturate(.5+.5*(g.age-age)/width);
        if(w<=0)continue;
        float prev=g.mask;
        g.age=lerp(g.age,age,w)-width*w*(1-w);
        g.mask=min(prev,max(g.age,stemRadius+along-limbs[i].w));
        g.cut=max(g.cut,min(prev-stemRadius,along-limbs[i].w));
        // Exact smooth-min gradient away from the piths.
        g.normal=lerp(g.normal,delta/max(r,.0001),w);
        g.flow=lerp(g.flow,axis,w);
    }
    return g;
}
float3x3 axes(float3 p) {
    float2 u=material(p);
    float2 dx=deriv(p,float3(.005,0,0)),dy=deriv(p,float3(0,.005,0)),dz=deriv(p,float3(0,0,.005));
    float3 gu=float3(dx.x,dy.x,dz.x),gv=float3(dx.y,dy.y,dz.y);
    float3 stemL=normalize(cross(gu,gv));
    float r=length(u);
    Growth g=growth(p,r,(gu*u.x+gv*u.y)/max(r,.0001),stemL);
    float3 R=length(g.normal)<.0001 ? float3(0,0,0) : normalize(g.normal);
    float3 tangent=g.flow-dot(g.flow,R)*R;
    float3 L=length(tangent)<.0001 ? normalize(cross(R,abs(R.x)<.8?float3(1,0,0):float3(0,1,0))) : normalize(tangent);
    return float3x3(L,R,cross(L,R));
}
float3x3 tensor(float3x3 f,float3 w) {
    return mul(transpose(f),float3x3(f[0]*w.x,f[1]*w.y,f[2]*w.z));
}
float4 vs(uint id:SV_VertexID):SV_Position {
    return float4(id==2 ? 3 : -1,id==1 ? 3 : -1,0,1);
}
float segment(float2 q,float2 d) {
    return length(q-d*clamp(dot(q,d)/max(dot(d,d),1e-8),-1,1));
}
float3 ink(int i){
    return i==0 ? float3(.06,.23,.8) : i==1 ? float3(.65,.07,.2) : float3(0,.4,.32);
}
float ringPhase(float r){
    return (r+.145*sin(1.8*r)+.074*sin(3.42*r))/pitch;
}
// Cumulative latewood in phase coordinates. Integrating all crossed bands
// prevents a whole soft layer disappearing underneath a resistant ring.
float latewood(float phase){
    return floor(phase)*band+clamp(frac(phase)-.5+.5*band,0,band);
}
// Negative inside. The stored material axes and ring ages never move.
float worn(float3 p,float2 uv,Growth g){
    float wall=g.mask-stemRadius;
    float cap=max(-p.z,p.z-stemLength);
    float original=max(wall,cap);
    if(wearOn==0 || wearDepth==0 || original < -wearDepth-.2) return original;
    float phase=ringPhase(g.age);
    float hard=1-smoothstep(.35*band,.52*band,abs(frac(phase)-.5));
    float exposure=wearDepth;
    if(patchiness>0){
        float3 broad=noise3(p/14+float3(4.5,8,2));
        float3 local=noise3(p/5.5+float3(3,5.3,1));
        exposure*=lerp(1,saturate(.64+.82*broad.x+.38*local.y),patchiness);
    }
    // Sample a cylindrical shell in fibre coordinates so the same bundle
    // keeps its strength along its length and through successive layers.
    if(fibreVariation>0){
        float2 shell=uv*(stemRadius/max(length(uv),.001));
        float3 grain=noise3(float3(shell/1.65,p.z/28)+float3(1.2,6.7,5.3));
        float3 detail=noise3(float3(shell/.84,p.z/16)+float3(4.2,7.1,2.4));
        float soft=smoothstep(-.39,.38,grain.x+.37*detail.z);
        exposure*=lerp(1,.14+.86*soft,fibreVariation*smoothstep(0,2,length(uv)));
    }
    float cost=5*resistance;
    float endWear=exposure/(1+cost*hard);
    float barrier=pitch*max(0,latewood(ringPhase(stemRadius))-latewood(phase));
    // On a cut stub the mask is set by the cutting plane. The wear front
    // may arrive from either the radial surface or the cut face.
    float side=g.age-stemRadius+exposure-cost*barrier;
    float lateral=max(side,g.cut+endWear);
    return max(original,max(lateral,cap+endWear));
}
float4 ps(float4 pos:SV_Position):SV_Target {
    if(inspect>1){
        // Pack a 72 x 72 x 164 grid into a single float render target.
        uint j=uint(pos.x);
        float3 v=(float3(j%72,j/72,floor(pos.y))-float3(35.5,35.5,1.5))*.625;
        v*=float3(max(.62,scaleXY),max(.62,scaleXY),stemLength/100);
        float2 coord=material(v);
        return worn(v,coord,growth(v,length(coord),0,0));
    }
    float3 pp=world(probe);
    float2 probeUV=material(pp);
    float probeDistance=worn(pp,probeUV,growth(pp,length(probeUV),0,0));
    if(inspect>0){
        float3x3 F=axes(pp);
        float3x3 A=tensor(F,float3(1,.5,.25));
        int j=int(pos.x);
        return float4(j<3 ? F[min(j,2)] : A[max(0,j-3)],stemRadius+probeDistance);
    }
    float2 xy=(pos.xy/size-.5)*float2(30,-30)*max(.62,scaleXY);
    float3 p=world(xy);
    float2 uv=material(p);
    Growth g=growth(p,length(uv),0,0);
    float r=g.age, px=30*max(.62,scaleXY)/size;
    float2 lines=abs(frac(xy+.5)-.5);
    float3 col=float3(.988,.984,.96)-.06*(1-smoothstep(0,px,min(lines.x,lines.y)));
    col-=.09*(1-smoothstep(0,px,min(abs(xy.x),abs(xy.y))));
    float phase=ringPhase(r);
    float aa=max(.01,.5*fwidth(phase));
    float distance=worn(p,uv,g);
    float edge=max(.001,.65*fwidth(distance));
    float original=max(g.mask-stemRadius,max(-p.z,p.z-stemLength));
    float lineWidth=fwidth(original);
    if(distance<edge && inSpan(p)){
        float d=frac(phase);
        float stripe=1-smoothstep(.35*band-aa,.52*band+aa,abs(d-.5));
        float ray=sin(79*atan2(uv.y,uv.x+1e-7)+.6*sin(r));
        float noise=frac(52.982*frac(dot(pos.xy,float2(.06711,.005837))));
        float t=.82-.30*d-.38*stripe+.07*sin(12*phase)+.04*ray+.05*cos(3.1*phase)+.09*(noise-.5);
        float3 wood=lerp(float3(.31,.15,.07),float3(1,.855,.59),t);
        if(tiltMode>0)wood=lerp(float3(.04,.20,.23),float3(.99,.83,.47),saturate(length(axes(p)[0].xy)*3));
        col=lerp(wood,col,smoothstep(-edge,edge,distance));
        if(overlay>0 && distance<-.5){
            float2 cell=round(xy/1.35)*1.35;
            int k=int(overlay)-1;
            float2 dir=projectAxis(axes(world(cell))[k]);
            float dist=segment(xy-cell,dir*.58);
            col=lerp(ink(k),col,smoothstep(.024,.024+px,dist));
        }
    }
    if(showOriginal>0 && wearOn>0 && wearDepth>0 && lineWidth>.0001)
        col=lerp(col,float3(.07,.38,.63),1-smoothstep(.42*lineWidth,1.35*lineWidth,abs(original)));
    float2 q=xy-probe;
    if(length(q)<3.2 && probeDistance<=0){
        float3x3 f=axes(pp);
        [unroll]for(int i=0;i<3;i++){
            float s=segment(q,projectAxis(f[i])*3);
            col=lerp(1,col,smoothstep(.11,.15,s));
            col=lerp(ink(i),col,smoothstep(.05,.09,s));
        }
        if(length(q)<.21)col=length(q)<.14 ? 1 : .1;
    }
    return float4(col,1);
}

struct Vertex { float3 p; float3 n; };
StructuredBuffer<Vertex> mesh : register(t0);
struct Projected {
    float4 clip : SV_Position;
    float3 normal : NORMAL;
    float plane : TEXCOORD;
};
float3 camera(float3 v) {
    float2 horizontal=float2(cos(yaw),sin(yaw));
    float front=dot(v.xy,float2(horizontal.y,-horizontal.x));
    return float3(dot(v.xy,horizontal),
                  v.z*cos(elevationView)-front*sin(elevationView),
                  v.z*sin(elevationView)+front*cos(elevationView));
}
Projected hullVS(uint id : SV_VertexID) {
    Vertex v=mesh[id];
    float3 q=camera(v.p-float3(0,0,stemLength*.5));
    float zoom=max(stemLength/100,max(.62,scaleXY)*.87);
    Projected o;
    o.clip=float4(q.x/(25*zoom),q.y/(60*zoom),.5-q.z/(140*zoom),1);
    o.normal=camera(v.n);
    o.plane=dot(v.p-world(0),float3(rightZ,0,-rightX));
    return o;
}
float4 hullPS(Projected i) : SV_Target {
    float3 n=normalize(i.normal);
    float diffuse=saturate(dot(n,normalize(float3(-.64,.72,.56))));
    float spec=pow(saturate(dot(n,normalize(float3(-.32,.36,1)))),22);
    float3 c=float3(.82,.76,.66)*(.43+.61*diffuse)+.11*spec+.045*n.y;
    if(trace>0) c=lerp(c,float3(.03,.38,.77),1-smoothstep(.12,.28,abs(i.plane)));
    return float4(c,1);
}

