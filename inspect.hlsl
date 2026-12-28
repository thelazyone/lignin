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
    float detailZoom, panX, panY, displayMode;
    float hullZoom, hullX, hullY, gridScale;
    float spotSpacing, spotLength, spotStrength, seed;
    float4 cuts[4]; // cut normal and distance along branch from pith
    float extension, transverseScale, manualMode, manualTip;
    float pitSpread, pitDepth, propagation, opening;
    float splitAngle, splitCount, splitting, splitBase;
    float strain, passes, iteration, sideWear;
    float coreDensity, firstSlice, axialScale, atlasSize;
    float4 faults[4]; // angle, radius, height, excess strain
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
    float3 offset=(seed-7)*float3(.717,.391,.583);
    float3 move=.26*mediumWarp*noise3(mPos/3.2+offset+float3(2.1,7.3,1.9))
               +.069*fineWarp*noise3(fPos/1.05+offset.yzx+float3(6.7,1.3,5.2));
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
    // Local pitch approaches the requested spacing away from the pith.
    float core=.16*stemRadius;
    return (r+(coreDensity-1)*core*(1-exp(-r/core)))/pitch;
}
// Smooth, periodic latewood peaks. The dark band control sets their width.
float hardness(float phase){
    float d=abs(frac(phase)-.5);
    float shoulder=min(.058,.43*min(band,1-band));
    return 1-smoothstep(.5*band-shoulder,.5*band+shoulder,d);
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
    float strength=hardness(phase);
    float result=wearDepth*(1-resistance*.97*strength);
    // At coarse voxel pitches suppress frequencies above the mesh Nyquist limit.
    float localPitch=pitch/(1+(coreDensity-1)*exp(-age/(.16*stemRadius)));
    float quality=smoothstep(.48,1.55,localPitch*min(band,1-band)*gridScale/(.625*transverseScale));
    if(inspect>1)result=lerp(wearDepth*(1-resistance*.97*band),result,quality);
    return result;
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
    // Neighbouring growth layers carry different bundles. Both angle and
    // radius are constant along L in each unmixed material coordinate chart.
    float depth=length(uv)-radiusMM;
    a+=.29*sin(2.8*depth+.7*sin(6*a)+.3*cos(13*a))/max(.3,radiusMM);
    return float3(density(a-da,radiusMM),density(a,radiusMM),density(a+da,radiusMM));
}
// The envelope selects a growth value; it never changes the age of a point.
// Integer angular orders are seamless at +/-pi. Independent, slow axial
// phases create local extrema where a ring can close on itself.
float envelope(float3 p){
    float2 d=p.xy-centre(p.z);
    float a=atan2(d.y,d.x+1e-7)-.28*radians(twist)*(p.z/stemLength-.5);
    float t=(p.z-46)*6.2831853/driftLength+.71*(seed-7);
    float u=a+.042*sin(3*a+.47*t)+.028*cos(5*a-.33*t);
    float f=.37*sin(7*u+.64*t+.5)+.28*cos(9*u-1.10*t+1.3)
           +.22*sin(14*u+.36*t-1.1)+.13*cos(4*u-1.37*t);
    return (stockOffset+variation*f)*smoothstep(0,.65*stemRadius,length(d));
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
        float plane=dot(v-axis*cuts[i].w,cuts[i].xyz);
        g.mask=min(prev,max(g.age-g.offset,stemRadius+plane));
        g.mixAmount=w;g.limb=i;
        if(plane > -wearDepth-.1 && wearOn>0){
            float3 face=v-cuts[i].xyz*plane;
            float cutAge=stemRadius-roots[i].w+length(face-axis*dot(face,axis));
            plane+=endDepth(cutAge);
        }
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
// A sparse population of tapered defects in periodic material charts.
// Each spot can weaken several adjacent fibres with different intensities.
float3 seededBands(float2 uv,float radiusMM,float longitudinal,float chart){
    float3 densityHere=fibreBands(uv,radiusMM);
    if(spotStrength<=0)return densityHere;
    float n=max(4,round(6.2831853*radiusMM/spotSpacing));
    float arc=atan2(uv.y,uv.x+1e-8)*n/6.2831853;
    float stepMM=6.2831853*radiusMM/n;
    float3 influence=0;
    float h=longitudinal/spotLength;
    [loop] for(int j=-1;j<=1;j++){
        float row=floor(h)+j;
        float shift=frac((row+chart)*.618034);
        float column=floor(arc+shift);
        float id=column-n*floor(column/n);
        uint hash=uint(id)*0x9e3779b9u ^ asuint(int(row))*0x85ebca6bu ^ uint(seed+chart*97)*0xc2b2ae35u;
        hash^=hash>>16;hash*=0x7feb352du;hash^=hash>>15;
        float4 rand=float4(hash&255,(hash>>8)&255,(hash>>16)&255,hash>>24)/255.;
        float along=(h-row-.15-.7*rand.y)/(.32+.49*rand.z);
        float centreArc=.3+.4*rand.x+.024*sin(along*4+rand.z*5);
        float width=min(.26*stepMM,.21+.55*rand.w);
        float3 across=((arc+shift-column-centreArc)*stepMM+float3(-.105,0,.105))/width;
        float3 lobe=saturate(1-along*along-across*across);
        influence=max(influence,lobe*lobe*(.35+.65*rand.z));
    }
    float3 weak=1-densityHere;
    // Wider bundles survive the hull sampling step. Their labels stay
    // fixed along L, while a slow axial modulation breaks up long grooves.
    float a=atan2(uv.y,uv.x+1e-8);
    float nWide=max(5,round(radiusMM*6.2831853/1.26));
    float3 u=a+float3(-.105,0,.105)/max(.3,radiusMM);
    float3 phase=nWide*u+1.12*sin(7*u+seed)+.72*sin(13*u+chart)+.8*(length(uv)-radiusMM);
    float3 bundle=saturate(.43+.31*cos(phase)+.21*sin(round(nWide*.61)*u+seed)
                    +.14*cos(3*u+longitudinal*.27)+.14*sin(phase*2+9*u));
    float3 damaged=saturate(.36*weak+.60*bundle+influence*(.58+.42*weak));
    return 1-lerp(weak,damaged,spotStrength);
}
float3 localBands(float3 p,float2 uv,Growth g){
    float3 bands=seededBands(uv,stemRadius,p.z,0);
    if(g.mixAmount>0){
        int i=g.limb;
        float2 local=limbUV(p-roots[i].xyz,limbs[i].xyz);
        bands=lerp(bands,seededBands(local,roots[i].w,dot(p-roots[i].xyz,limbs[i].xyz),i+1),g.mixAmount);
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
// One sparse population of larger losses in the same angular/axial chart.
// The upper tail widens, lengthens and deepens just a few defects.
float pocket(float2 uv,float radiusMM,float longitudinal,float chart){
    float n=max(3,round(6.2831853*radiusMM/(2.25*spotSpacing)));
    float arc=atan2(uv.y,uv.x+1e-8)*n/6.2831853;
    float stepMM=6.2831853*radiusMM/n;
    float h=longitudinal/max(2,spotLength*.68);
    float result=0;
    [loop] for(int j=-1;j<=1;j++){
        float row=floor(h)+j;
        float shift=frac((row+chart)*.3571);
        float column=floor(arc+shift);
        float id=column-n*floor(column/n);
        uint hash=uint(id)*0xb5297a4du ^ asuint(int(row))*0x68e31da4u ^ uint(seed+chart*97+21)*0x1b56c4e9u;
        hash^=hash>>16;hash*=0x846ca68bu;hash^=hash>>16;
        float4 rnd=float4(hash&255,(hash>>8)&255,(hash>>16)&255,hash>>24)/255.;
        float tail=pitSpread*rnd.w*rnd.w*rnd.w;
        float along=(h-row-.18-.64*rnd.y)/(.115+.14*rnd.z+.44*tail);
        float across=(arc+shift-column-.5-.27*(rnd.x-.5)-.023*sin(along*4+id))*stepMM;
        float width=min(.33*stepMM,.115+.12*rnd.x+1.14*tail);
        float d=saturate(1-along*along-across*across/(width*width));
        result=max(result,d*d*(.09+.91*tail));
    }
    return result;
}
// Positive in the void. At fixed material coordinates the split follows
// the fibre; varying propagation moves the front down and across the stem.
float splitField(float2 uv,float height){
    if(splitting==0 || propagation<=0 || opening<=0)return -1000;
    float result=-1000;
    [loop]for(int k=0;k<int(splitCount);k++){
        float4 f=faults[k];
        if(f.w<=0)continue;
        float power=propagation*(k==0?1:.36+.42*saturate(f.w));
        float through=smoothstep(.57,1,power);
        float extent=stemLength*power*(lerp(.42,.93,saturate(f.w))+1.2*through);
        float depth=height-f.z;
        float advance=abs(depth)/max(.001,extent);
        if(advance>=1)continue;
        float2 radial=float2(cos(f.x),sin(f.x));
        float across=dot(uv,float2(-radial.y,radial.x));
        float x=dot(uv,radial);
        float reach=power*stemRadius*(.65+.65*saturate(f.w));
        float tip=f.y-reach*(1-.82*advance*advance)-3*stemRadius*through;
        if(manualMode>0)tip=stemRadius*(manualTip+(1-manualTip)*advance*advance-3*through);
        float width=.5*opening*(.36+.64*saturate(f.w))*(1-smoothstep(.15,1,advance));
        width*=min(1.25,(x-tip)/max(.1,stemRadius-tip));
        float turn=.13*sin(3*f.x+f.z)* (x-f.y)+.043*sin(.83*x+.19*depth+k);
        result=max(result,min(x-tip,min(extent-abs(depth),width-abs(across-turn))));
    }
    return result;
}
Texture2D<float4> peeled:register(t2);
SamplerState linearClamp:register(s0);
#define atlasSpan (diameter+4)
float peelLoss(float2 uv,float h){
    if(weatherOn==0 || passes==0 || weatherDepth==0)return 0;
    float2 st=saturate(uv/atlasSpan+.5);
    st.y=.5*(st.y+(h>stemLength*.5?1:0));
    return peeled.SampleLevel(linearClamp,st,0).x;
}
float peelLimit(){return weatherOn*min(.18*stemLength,passes*weatherDepth*1.6);}
float wallDepthAndStrength(float3 p,float2 uv,Growth g,out float strength){
    float soft=1-resistance*.94*hardness(ringPhase(stemRadius+g.offset));
    float base=wearOn*.32*wearDepth*soft;
    strength=1-soft;
    if((weatherOn==0 || weatherDepth==0)&&(detailView!=7||inspect!=0))return base;
    float3 weakness=1-alongFibres(p,uv,g);
    float3 rates=(.57+.43*soft)*weakness*weakness;
    float pit=0;
    if(pitDepth>0){
        pit=pocket(uv,stemRadius,p.z,0);
        if(g.mixAmount>0){
            int i=g.limb;
            float3 v=p-roots[i].xyz,axis=limbs[i].xyz;
            pit=lerp(pit,pocket(limbUV(v,axis),roots[i].w,dot(v,axis),i+1),g.mixAmount);
        }
        pit*=.36+.64*soft;
    }
    strength=1-saturate(sqrt(rates.y)+pit);
    if(weatherOn==0 || weatherDepth==0)return base;
    float wear=evolve(rates,weatherDepth*sideWear,.21);
    if(inspect>1)wear=lerp((.57+.43*soft)*weatherDepth*sideWear*.16,wear,
        smoothstep(.7,2.4,1.12*gridScale/(.625*transverseScale)));
    return base+wear+pitDepth*pit;
}
float wallDepth(float3 p,float2 uv,Growth g){
    float strength;
    return wallDepthAndStrength(p,uv,g,strength);
}
float worn(float3 p,float2 uv,Growth g){
    float cap=max(-p.z,p.z-stemLength);
    float wall=g.mask-stemRadius;
    float original=max(max(wall,cap),splitField(uv,p.z));
    if((wearOn*wearDepth+weatherOn*weatherDepth)==0 || original>1 || original < -max(wearDepth+peelLimit(),pitDepth+sideWear*weatherDepth+.32*wearDepth)-.25)return original;
    if(cap > -wearDepth-peelLimit()-.1){
        // Each layer follows the material chart as the front moves.


        cap+=endDepth(length(uv))+peelLoss(uv,p.z);
    }
    float side=g.age-stemRadius-g.offset;
    if(abs(side)<pitDepth*weatherOn+sideWear*weatherDepth+.32*wearDepth+.1)side+=wallDepth(p,uv,g);
    return max(original,max(cap,max(side,g.cut)));
}
float4 ps(float4 pos:SV_Position):SV_Target {
    if(inspect>1){
        uint s=72*uint(gridScale);
        if(inspect==3){
            uint2 pixel=uint2(pos.xy);
            float2 xy=float2(pixel%s)-(.5*s-.5);
            float layer=firstSlice+pixel.x/s+8*(pixel.y/s);
            float3 pointMM=float3(xy*transverseScale/gridScale,(layer-1.5)*stemLength/(100*axialScale))*.625;
            float2 label=material(pointMM);
            return worn(pointMM,label,growth(pointMM,length(label),0,0));
        }
        uint j=uint(pos.x)+(uint(pos.y)%uint(gridScale))*72*s;
        float3 v=float3((float2(j%s,j/s)-(.5*s-.5))/gridScale,floor(pos.y/gridScale)-1.5)*.625;
        v*=float3(transverseScale,transverseScale,stemLength/100);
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
    float2 xy=((pos.xy/size-.5)/detailZoom+float2(panX,panY))*float2(30,-30)*max(.62,scaleXY);
    float3 p=world(xy);
    float2 uv=material(p);
    Growth g=growth(p,length(uv),0,0);
    float r=g.age, px=30*max(.62,scaleXY)/(size*detailZoom);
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
        float stripe=lerp(1-smoothstep(.5*band-.058-aa,.5*band+.058+aa,abs(d-.5)),band,smoothstep(.18,.5,aa));
        float ray=noise3(float3(uv*1.45,p.z*.06)+seed).x;
        float noise=frac(52.982*frac(dot(pos.xy,float2(.06711,.005837))));
        float t=.82-.30*d-.38*stripe+.07*sin(12*phase)-.095*ray+.05*cos(3.1*phase)+.09*(noise-.5);
        float3 wood=lerp(float3(.19,.19,.19),float3(.96,.96,.96),t);
        if(tiltMode>0)wood=lerp(float3(.10,.10,.10),float3(.88,.88,.88),saturate(length(axes(p)[0].xy)*3));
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
    return float4(col.yyy,1);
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
    float zoom=max(stemLength/100,transverseScale*.87);
    Projected o;
    o.pos=v.p;
    o.clip=float4((float2(q.x/25,q.y/60)/zoom-float2(hullX,hullY))*hullZoom,.5-q.z/(140*zoom),1);
    o.normal=camera(v.n);
    o.plane=dot(v.p-world(0),float3(rightZ,0,-rightX));
    return o;
}
float4 hullPS(Projected i) : SV_Target {
    float3 n=normalize(i.normal);
    // Resolve sub-voxel grooves as a filtered normal correction. The mesh
    // already carries the low-frequency part of the recession.
    if(weatherOn>0 || wearOn>0){
        float2 uv=material(i.pos);
        Growth g=growth(i.pos,length(uv),0,0);
        float cap=min(i.pos.z,stemLength-i.pos.z);
        float lod=1-smoothstep(.7,2.4,1.12*gridScale/(.625*transverseScale));
        float weak=1-localBands(i.pos,uv,g).y;
        float soft=1-resistance*.94*hardness(ringPhase(stemRadius+g.offset));
        float fine=weatherOn*weatherDepth*sideWear*lod*(weak*weak-.27)*(.57+.43*soft);
        float capLod=1-smoothstep(1.9,4.4,pitch*gridScale/(.625*transverseScale));
        float r=length(material(float3(i.pos.xy,i.pos.z<stemLength*.5?0:stemLength)));
        float h=lerp(capLod*endDepth(r),fine,smoothstep(.45,1.3,cap));
        float pitchPx=hullZoom*12/max(stemLength/100,transverseScale*.87);
        float footprint=fwidth(ringPhase(r));
        float resolvedCap=(1-smoothstep(.058,.17,footprint))*smoothstep(6,14,pitch*pitchPx);
        float filter=lerp(resolvedCap,smoothstep(5,13,.51*pitchPx),smoothstep(.45,1.3,cap));
        n=normalize(n+float3(ddx(h),-ddy(h),0)*pitchPx*filter*saturate(n.z*2));
    }
    float diffuse=saturate(dot(n,normalize(float3(-.64,.72,.56))));
    float spec=pow(saturate(dot(n,normalize(float3(-.32,.36,1)))),22);
    float3 pigment=.78;
    float3 c=pigment*(.43+.61*diffuse)+.11*spec+.045*n.y;
    if(trace>0) c=lerp(c,float3(.05,.05,.05),1-smoothstep(.12,.28,abs(i.plane)));
    return float4(c,1);
}












