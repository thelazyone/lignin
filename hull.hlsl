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
    float mediumWarp, fineWarp, spare0, spare1;
};

// Rotate +Z about world Y. The origin of the slice is (pivotX,0,z).
float3 world(float2 q) {
    return float3(pivotX + q.x*rightX, q.y, z + q.x*rightZ);
}
float2 projectAxis(float3 d) {
    return float2(d.x*rightX+d.z*rightZ,d.y);
}
bool inSpan(float3 p) { return p.z>=0 && p.z<=100; }

// The preimage of a fixed (u,v) is a fibre. Units are mm.
float2 material(float3 p) {
    float a = radians(twist)*(p.z-50)/100;
    float2 center = bend*float2(sin(.054*p.z-1.6)+.13*sin(.14*p.z), .62*cos(.069*p.z+.2));
    float2 d = p.xy-center;
    float2 q = float2(dot(d,float2(cos(a),sin(a))),dot(d,float2(-sin(a),cos(a))));
    q /= float2(1.07,.93)*(1-.0016*(p.z-50));
    float h=q.x, k=q.y, m=.042*p.z;
    q+=irregularity*float2(
        .39*(sin(.54*k+m)-sin(m))+.24*sin(.81*h+.31*k)+.065*sin(1.7*k-.65*h),
        .36*(cos(.56*h-m)-cos(m))+.18*sin(.83*k-.42*h)+.049*sin(1.85*h+.51*k));
    // Two pairs of shears preserve the pith and have unit transverse determinant.
    float t=.38*p.z;
    q.x+=mediumWarp*.135*(sin(2.15*q.y+t)-sin(t));
    q.y+=mediumWarp*.118*(sin(2.43*q.x-.83*t)+sin(.83*t));
    t=.93*p.z;
    q.x+=fineWarp*.034*(sin(6.7*q.y-t)+sin(t));
    q.y+=fineWarp*.031*(sin(7.4*q.x+.89*t)-sin(.89*t));
    return q;
}
float2 deriv(float3 p,float3 delta) {
    return (material(p+delta)-material(p-delta))/.01;
}
// A branch starts growing later than the stem. Its growth coordinate
// reaches 10 at the specified radius. A separate mask clips the sawn end.
struct Growth { float age; float mask; float3 normal; float3 flow; };
Growth growth(float3 p,float stem,float3 normal,float3 flow) {
    Growth g;
    g.age=g.mask=stem;g.normal=normal;g.flow=flow;
    [loop] for(int i=0;i<int(count);i++){
        float3 v=p-roots[i].xyz, axis=limbs[i].xyz;
        float along=dot(v,axis);
        float3 delta=v-axis*max(along,0);
        float r=length(delta);
        float age=10-roots[i].w+r;
        float w=saturate(.5+.5*(g.age-age)/blendWidth);
        if(w<=0)continue;
        float prev=g.mask;
        g.age=lerp(g.age,age,w)-blendWidth*w*(1-w);
        g.mask=min(prev,max(g.age,10+along-limbs[i].w));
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
float4 ps(float4 pos:SV_Position):SV_Target {
    if(inspect>1){
        // Pack a 72 x 72 x 164 grid into a single float render target.
        uint j=uint(pos.x);
        float3 v=(float3(j%72,j/72,floor(pos.y))-float3(35.5,35.5,1.5))*.625;
        float outer=growth(v,length(material(v)),0,0).mask-10;
        return max(outer,max(-v.z,v.z-100));
    }
    float3 pp=world(probe);
    if(inspect>0){
        float3x3 F=axes(pp);
        float3x3 A=tensor(F,float3(1,.5,.25));
        int j=int(pos.x);
        return float4(j<3 ? F[min(j,2)] : A[max(0,j-3)],growth(pp,length(material(pp)),0,0).mask);
    }
    float2 xy=(pos.xy/size-.5)*float2(30,-30);
    float3 p=world(xy);
    float2 uv=material(p);
    Growth g=growth(p,length(uv),0,0);
    float r=g.age, px=30/size;
    float2 lines=abs(frac(xy+.5)-.5);
    float3 col=float3(.988,.984,.96)-.06*(1-smoothstep(0,px,min(lines.x,lines.y)));
    col-=.09*(1-smoothstep(0,px,min(abs(xy.x),abs(xy.y))));
    float phase=(r+.145*sin(1.8*r)+.074*sin(3.42*r))/pitch;
    float aa=max(.01,.5*fwidth(phase));
    float edge=max(.001,fwidth(g.mask));
    if(g.mask<10+edge && inSpan(p)){
        float d=frac(phase);
        float stripe=1-smoothstep(.35*band-aa,.52*band+aa,abs(d-.5));
        float ray=sin(79*atan2(uv.y,uv.x+1e-7)+.6*sin(r));
        float noise=frac(52.982*frac(dot(pos.xy,float2(.06711,.005837))));
        float t=.82-.30*d-.38*stripe+.07*sin(12*phase)+.04*ray+.05*cos(3.1*phase)+.09*(noise-.5);
        float3 wood=lerp(float3(.31,.15,.07),float3(1,.855,.59),t);
        if(tiltMode>0)wood=lerp(float3(.04,.20,.23),float3(.99,.83,.47),saturate(length(axes(p)[0].xy)*3));
        col=lerp(wood,col,smoothstep(10-edge,10+edge,g.mask));
        if(overlay>0 && g.mask<9.5){
            float2 cell=round(xy/1.35)*1.35;
            int k=int(overlay)-1;
            float2 dir=projectAxis(axes(world(cell))[k]);
            float dist=segment(xy-cell,dir*.58);
            col=lerp(ink(k),col,smoothstep(.024,.024+px,dist));
        }
    }
    float2 q=xy-probe;
    if(length(q)<3.2 && growth(pp,length(material(pp)),0,0).mask<=10 && inSpan(pp)){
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
    float3 q=camera(v.p-float3(0,0,50));
    Projected o;
    o.clip=float4(q.x/25,q.y/60,.5-q.z/140,1);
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

