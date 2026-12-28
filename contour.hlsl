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
    float wearDepth, resistance, weatherDepth, shield;
    float showOriginal, wearOn, weatherOn, detailView;
    float variation, driftLength, stockOffset, showGrain;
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
float ringPhase(float r){
    return (r+.145*sin(1.8*r)+.074*sin(3.42*r))/pitch;
}
// Smooth, periodic latewood peaks. The dark band control sets their width.
float hardness(float phase){
    float d=abs(frac(phase)-.5);
    return 1-smoothstep(.12*band,.21+.38*band,d);
}
// Local height evolution. Neighbouring columns have their own wear rates.
// A recessed centre sees less exposure while proud material sees more.
float evolve(float3 rates,float depth,float width){
    float3 h=0;
    [loop] for(int step=0;step<10;step++){
        float3 nearby=.5*(h.xxy+h.yzz);
        float3 recess=(h-nearby)/max(.025,width);
        float3 visibility=(1+.3*saturate(-recess))/(1+shield*max(0,recess));
        h+=rates*visibility*(depth*.1);
    }
    return min(depth,h.y);
}
float endDepth(float age){
    if(wearOn==0 || wearDepth<=0)return 0;
    float phase=ringPhase(age);
    float3 strength=float3(hardness(phase-.22),hardness(phase),hardness(phase+.22));
    return evolve(1-resistance*.94*strength,wearDepth,.21*pitch);
}
float2 limbUV(float3 delta,float3 axis){
    float3 u=normalize(float3(-axis.y,axis.x,0));
    return float2(dot(delta,u),dot(delta,cross(axis,u)));
}
// The same periodic density drives both tangential colour and fibre strength.
// Integer angular frequencies close exactly across the atan2 seam.
float density(float angle,float radiusMM){
    float n=max(9,round(6.2831853*radiusMM/.51));
    float t=n*angle+.66*sin(7*angle)+.43*sin(19*angle);
    return saturate(.5+.24*sin(t)+.18*sin(t*2+5*angle+.9)+
                    .16*cos(round(n*.63)*angle+.42*sin(11*angle))+.10*sin(3*t-.8));
}
float3 fibreBands(float2 uv,float radiusMM){
    float a=atan2(uv.y,uv.x+1e-8),da=.105/max(.3,radiusMM);
    return float3(density(a-da,radiusMM),density(a,radiusMM),density(a+da,radiusMM));
}
// The envelope selects a growth value; it never changes the age of a point.
// Integer angular orders are seamless at +/-pi. Independent, slow axial
// phases create local extrema where a ring can close on itself.
float envelope(float3 p){
    float2 d=p.xy-centre(p.z);
    float a=atan2(d.y,d.x+1e-7)-.28*radians(twist)*(p.z/stemLength-.5);
    float t=(p.z-46)*6.2831853/driftLength;
    float u=a+.042*sin(3*a+.47*t)+.028*cos(5*a-.33*t);
    float f=.37*sin(7*u+.64*t+.5)+.28*cos(9*u-1.10*t+1.3)
           +.22*sin(14*u+.36*t-1.1)+.13*cos(4*u-1.37*t);
    return (stockOffset+variation*f)*smoothstep(0,.65*stemRadius,length(d));
}
float3 sideColour(float age,float fibre){
    float phase=ringPhase(age);
    float dark=hardness(phase);
    float v=.79-.39*dark+.065*sin(6.2831853*phase)-.13*(fibre-.5);
    return lerp(float3(.29,.135,.064),float3(1,.855,.61),v);
}
// A branch starts growing later than the stem. Its growth coordinate
// reaches 10 at the specified radius. A separate mask clips the sawn end.
struct Growth { float age; float mask; float3 normal; float3 flow; float cut; float mixAmount; int limb; float offset; };
Growth growth(float3 p,float stem,float3 normal,float3 flow) {
    Growth g;
    g.offset=envelope(p);
    g.age=stem;g.mask=stem-g.offset;g.normal=normal;g.flow=flow;g.cut=-1000;g.mixAmount=0;g.limb=0;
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
        g.mask=min(prev,max(g.age-g.offset,stemRadius+along-limbs[i].w));
        g.mixAmount=w;g.limb=i;
        float plane=along-limbs[i].w;
        if(plane > -wearDepth-.1 && wearOn>0)plane+=endDepth(age);
        g.cut=max(g.cut,min(prev-stemRadius,plane));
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
float3 localBands(float3 p,float2 uv,Growth g){
    float3 bands=fibreBands(uv,stemRadius);
    if(g.mixAmount>0){
        int i=g.limb;
        float2 local=limbUV(p-roots[i].xyz,limbs[i].xyz);
        bands=lerp(bands,fibreBands(local,roots[i].w),g.mixAmount);
    }
    return bands;
}
// On straight runs, material labels are constant along L. In collars,
// integrate the strength signal along short streamlines in both directions.
float3 alongFibres(float3 p,float2 uv,Growth g){
    float3 bands=localBands(p,uv,g);
    float blend=4*g.mixAmount*(1-g.mixAmount);
    if(blend<.002)return bands;
    float3 sum=bands;
    float3 q=p;
    [loop] for(int j=0;j<6;j++){
        if(j==3)q=p;
        q+=(j<3?-.20:.20)*axes(q)[0];
        float2 v=material(q);
        Growth next=growth(q,length(v),0,0);
        sum+=localBands(q,v,next);
    }
    return lerp(bands,sum/7,blend);
}
float wallDepth(float3 p,float2 uv,Growth g){
    float soft=1-resistance*.94*hardness(ringPhase(stemRadius+g.offset));
    float base=wearOn*.06*wearDepth*soft;
    if(weatherOn==0 || weatherDepth==0)return base;
    float3 weakness=1-alongFibres(p,uv,g);
    float3 rates=(.12+.88*soft)*weakness*weakness;
    return base+evolve(rates,weatherDepth,.105);
}
float worn(float3 p,float2 uv,Growth g){
    float cap=max(-p.z,p.z-stemLength);
    float wall=g.mask-stemRadius;
    float original=max(wall,cap);
    if((wearOn*wearDepth+weatherOn*weatherDepth)==0 || original>1 || original < -max(wearDepth,weatherDepth)-.25)return original;
    if(wearOn>0 && cap > -wearDepth-.1){
        // Evaluate at the undeformed cut. The ring cannot change identity
        // as a column recedes. At each end its centre is the local pith.
        float3 face=float3(p.xy,p.z<stemLength*.5?0:stemLength);
        cap+=endDepth(length(material(face)));
    }
    float side=g.age-stemRadius-g.offset;
    if(abs(side)<weatherDepth+.3)side+=wallDepth(p,uv,g);
    return max(original,max(cap,max(side,g.cut)));
}
// Directional light on the same recession heights used by the solid.
float4 relief(float2 xy){
    float3 bg=float3(.95,.956,.962);
    float mm=30*max(.62,scaleXY)/size;
    float height=0,dist=0;
    float3 pigment=float3(.84,.72,.56);
    if(detailView==7){
        // Front (+X) relief. Find the unworn surface and evaluate the
        // small displacement there. Rays missing the stock remain blank.
        float3 p=float3(1.95*stemRadius+3,xy.x,z+xy.y);
        float outside=p.x, inside=-1e4;
        #ifdef DETAIL_PASS
        [loop] for(int step=0;step<92;step++){
        #else
        [loop] for(int step=0;step<46;step++){
        #endif
            float r=growth(p,length(material(p)),0,0).mask-stemRadius;
            if(abs(r)<.00025 || p.x < -stemRadius*1.8)break;
            if(r>0)outside=p.x;else inside=p.x;
            p.x=inside>-1e3 ? (inside+outside)*.5 : p.x-clamp(.68*r,
            #ifdef DETAIL_PASS
            .105,
            #else
            .018,
            #endif
            5);
        }
        float2 uv=material(p);
        Growth g=growth(p,length(uv),0,0);
        dist=max(abs(g.mask-stemRadius)-.045,max(-p.z,p.z-stemLength));
        height=p.x;
        if(dist<=0){
            float loss=wallDepth(p,uv,g);
            height-=loss;
            if(showGrain>0)pigment=sideColour(g.age-loss,localBands(p,uv,g).y);
        }
    }else{
        float age;
        if(detailView<=2){
            float h=detailView==1?stemLength:0;
            float2 uv=material(float3(centre(h)+xy,h));
            age=length(uv);
            dist=age-stemRadius-envelope(float3(centre(h)+xy,h));
        }else{
            int id=clamp(int(detailView)-3,0,3);
            float radiusMM=roots[id].w;
            mm=2.5*radiusMM/size;
            float2 q=xy*(mm*size/(30*max(.62,scaleXY)));
            age=stemRadius-radiusMM+length(q);
            float3 axis=limbs[id].xyz;
            float3 U=normalize(float3(-axis.y,axis.x,0));
            float3 face=roots[id].xyz+axis*limbs[id].w+q.x*U+q.y*cross(axis,U);
            dist=length(q)-radiusMM-envelope(face);
        }
        height=-endDepth(age);
    }
    float3 normal=normalize(float3(-ddx(height),ddy(height),mm));
    float3 light=normalize(float3(-.72,.62,.75));
    float diffuse=saturate(dot(normal,light));
    float highlight=pow(saturate(dot(normal,normalize(light+float3(0,0,1)))),24);
    float3 lit=pigment*(.39+.72*diffuse)+.085*highlight;
    return float4(lerp(lit,bg,smoothstep(-mm,mm,dist)),1);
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
    if(inspect==0 && detailView>0)return relief((pos.xy/size-.5)*float2(30,-30)*max(.62,scaleXY));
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
        float ray=2*localBands(p,uv,g).y-1;
        float noise=frac(52.982*frac(dot(pos.xy,float2(.06711,.005837))));
        float t=.82-.30*d-.38*stripe+.07*sin(12*phase)-.095*ray+.05*cos(3.1*phase)+.09*(noise-.5);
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
    if(showOriginal>0 && wearOn*wearDepth+weatherOn*weatherDepth>0 && lineWidth>.0001)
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
    float3 pos : TEXCOORD1;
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
    o.pos=v.p;
    o.clip=float4(q.x/(25*zoom),q.y/(60*zoom),.5-q.z/(140*zoom),1);
    o.normal=camera(v.n);
    o.plane=dot(v.p-world(0),float3(rightZ,0,-rightX));
    return o;
}
float4 hullPS(Projected i) : SV_Target {
    float3 n=normalize(i.normal);
    float diffuse=saturate(dot(n,normalize(float3(-.64,.72,.56))));
    float spec=pow(saturate(dot(n,normalize(float3(-.32,.36,1)))),22);
    float3 pigment=float3(.82,.76,.66);
    if(showGrain>0){
        float exposed=stemRadius+envelope(i.pos);
        float age=exposed-wearOn*.06*wearDepth*(1-resistance*.94*hardness(ringPhase(exposed)));
        float capDist=min(i.pos.z,stemLength-i.pos.z);
        if(capDist<1.6){
            float h=i.pos.z<stemLength*.5?0:stemLength;
            age=lerp(length(material(float3(i.pos.xy,h))),age,smoothstep(.35,1.3,capDist));
        }
        [loop] for(int j=0;j<int(count);j++){
            float3 v=i.pos-roots[j].xyz;
            float along=dot(v,limbs[j].xyz);
            float lateral=length(v-along*limbs[j].xyz);
            float w=(1-smoothstep(.2,.8,abs(along-limbs[j].w)))*(1-smoothstep(roots[j].w,roots[j].w+1,lateral));
            age=lerp(age,stemRadius-roots[j].w+lateral,w);
        }
        pigment=sideColour(age,.5);
    }
    float3 c=pigment*(.43+.61*diffuse)+.11*spec+.045*n.y;
    if(trace>0) c=lerp(c,float3(.03,.38,.77),1-smoothstep(.12,.28,abs(i.plane)));
    return float4(c,1);
}




