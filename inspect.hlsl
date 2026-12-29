cbuffer Params : register(b0) {
    float z, bend, twist, irregularity;
    float outerGap, hardWidth, tiltMode, overlay;
    float2 probe;
    float size, inspect;
    float angle, pivotX, rightX, rightZ;
    float count, radius, azimuth, elevation;
    float blendWidth, yaw, elevationView, trace;
    float4 roots[12]; // xyz pith position, w radius
    float4 limbs[12]; // xyz unit direction, w cut distance
    float mediumWarp, fineWarp, stemLength, diameter;
    float wearDepth, resistance, weatherDepth, shield;
    float showOriginal, wearOn, weatherOn, detailView;
    float variation, driftLength, stockOffset, showGrain;
    float detailZoom, panX, panY, displayMode;
    float hullZoom, hullX, hullY, gridScale;
    float spotSpacing, spotLength, spotStrength, seed;
    float4 cuts[12]; // cut normal and distance along branch from pith
    float extension, transverseScale, manualMode, manualTip;
    float pitSpread, pitDepth, propagation, opening;
    float splitAngle, splitCount, splitting, splitBase;
    float strain, passes, cutWear, sideWear;
    float coreDensity, firstSlice, axialScale, voxelPitch;
    float4 bendShape; // phase X, phase Y, secondary phase, frequency scale
    float4 grainShape; // irregularity, fibre, split and cross-section phases
    float4 ringStarts[32];
    float trimMode, chopDepth, chopWidth, chopCount;
    float pointAngle, facetCount, trimVariation, trimSeed;
    float4 strikes[12]; // old chop direction, reach, depth
    float4 faults[4]; // angle, radius, height, excess strain
    float radialChop, miscuts, misalignment, pointSeed;
    float4 tip,tipSlope;
    float4 facets[12],slips[12];
    float slashCount, slashDepth, slashRun, slashTilt;
    float slashVariation, slashSeed, slashMode, slashView;
    float4 slashes[24], bevels[24], anchors[24];
    float pitRadius,weatherCentre,exportPitch,weatherLayers;
    float4 bottomStrikes[12];
    float4 board;
    float sawAngle, sawn;
    float4 strikeDirs[12];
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
    h*=bendShape.w;
    return bend*float2(sin(.054*h+bendShape.x)+.13*sin(.14*h+bendShape.z),
                       .62*cos(.069*h+bendShape.y));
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
    float h=q.x, k=q.y, m=.042*p.z+grainShape.x;
    float c=cos(grainShape.w),s=sin(grainShape.w);
    h=dot(q,float2(c,s)); k=dot(q,float2(-s,c));
    q+=irregularity*float2(
        .39*(sin(.54*k+m)-sin(m))+.24*sin(.81*h+.31*k)+.065*sin(1.7*k-.65*h),
        .36*(cos(.56*h-m)-cos(m))+.18*sin(.83*k-.42*h)+.049*sin(1.85*h+.51*k));
    return q;
}

// One interval consists of a physical hard band followed by a variable gap.
// Search the same material-space boundaries for shading, wear and the hull.
float startAt(int i){return ringStarts[i>>2][i&3];}
float3 ringAt(float r){
    int i=0;
    [unroll]for(int bit=64;bit>0;bit>>=1){
        int next=i+bit;
        if(startAt(next)+.5*hardWidth<=r)i=next;
    }
    i=min(i,126);
    // Wrap midway through solid hard wood so both gap edges are continuous.
    float start=startAt(i);
    return float3(r-start,startAt(i+1)-start,i);
}
float ringPhase(float r){
    float3 ring=ringAt(r);
    return ring.z+(ring.x-.5*hardWidth)/ring.y;
}
float ringHard(float3 ring,float blur){
    float gap=ring.y-hardWidth;
    float x=ring.x-hardWidth;
    // The soft interval disappears continuously below the filter footprint.
    float edge=min(.065,.19*hardWidth)+blur;
    float soft=smoothstep(-edge,edge,x)-smoothstep(-edge,edge,x-gap);
    return 1-soft;
}
float hardness(float r){return ringHard(ringAt(r),0);}
// Initial ring-dependent recession of any exposed surface.

float ringLoss(float age){
    if(wearOn==0 || wearDepth<=0)return 0;
    float3 ring=ringAt(age);
    float gap=max(.0001,ring.y-hardWidth);
    float soft=1-ringHard(ring,0);
    float stepMM=.625*transverseScale/gridScale;
    // Sub-voxel gaps must not initiate isolated pits along an entire ring.
    bool peeling=weatherOn>0 && weatherDepth>0 && passes>0;
    if(peeling || inspect>1){
        float pitch=inspect>1?stepMM:voxelPitch;
        soft=lerp(gap/ring.y,soft,smoothstep(.35,1.4,min(gap,hardWidth)/pitch));
    }
    // Integrate a diminishing opening angle between the resistant walls.
    // Common recession is independent of the additional depth of the groove.
    float base=wearDepth*(1-resistance*.97);
    float freeDepth=wearDepth*resistance*.97;
    float result=base+soft*freeDepth*2/(1+sqrt(1+8*shield*freeDepth/gap));
    return result;
}
float2 limbUV(float3 delta,float3 axis){
    float3 u=normalize(float3(-axis.y,axis.x,0));
    return float2(dot(delta,u),dot(delta,cross(axis,u)));
}
// The same periodic density drives both tangential colour and fibre strength.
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
// The solid envelope and biological growth coordinate are separate.
// A C2 smooth minimum joins the stem and each tapered branch pith.
// Its derivative with respect to the second argument is the frame weight.
float2 joinAge(float a,float b,float width){
    float t=saturate(1-abs(a-b)/width);
    float w=.5*t*t;
    return float2(min(a,b)-width*t*t*t/6,a<b?w:1-w);
}
float fade5(float t){
    t=saturate(t);
    return t*t*t*(10+t*(6*t-15));
}
// Pull the stem fibre coordinates back towards each knot. At fixed fibre
// coordinates this moves the strand outwards, then lets it return over
// several branch radii. Keep the unwarped coordinates for the stock mask.
float2 fibreShift(float3 p){
    float2 shift=0;
    float total=0;
    [loop]for(int i=0;i<int(count);i++){
        float3 v=p-roots[i].xyz,axis=limbs[i].xyz;
        float2 outward=normalize(axis.xy);
        float2 side=float2(-outward.y,outward.x);
        float run=dot(v.xy,outward);
        if(run<=0)continue;
        float sizeAt=roots[i].w*(.5+.5*fade5(run/stemRadius));
        float across=dot(v.xy,side);
        float rise=v.z*length(axis.xy)-run*axis.z;
        float2 local=float2(.87*across, rise*.42)/sizeAt;
        float d2=dot(local,local);
        if(d2>=16)continue;
        float w=fade5(run/(.38*stemRadius))*exp(-.47*d2)*fade5((16-d2)/7);
        // The parent rings also swell outwards around a growing limb.
        // Pull their radial coordinate back over the same long approach,
        // so the ring follows the detour before meeting the branch pith.
        float lift=.23*sizeAt*run/(run+sizeAt);
        shift+=(side*across+outward*lift)*w;
        total+=w;
    }
    return shift*(.94*rsqrt(1+.36*total*total));
}
float2 fibreAt(float3 p){
    p.xy-=fibreShift(p);
    return material(p);
}
float2 deriv(float3 p,float3 delta) {
    return (fibreAt(p+delta)-fibreAt(p-delta))/.01;
}
struct Growth { float2 fibres; float age,mask; float3 normal,flow; float offset; float4 firstFour,middleFour,lastFour; };
Growth growth(float3 p,float2 stemUV,float3 normal,float3 flow){
    float stem=length(stemUV);
    Growth g=(Growth)0;
    g.offset=envelope(p);
    g.mask=stem-g.offset;
    float shell=stem;
    float width=blendWidth*scaleXY;
    float2 shift=fibreShift(p);
    g.fibres=stemUV;
    [branch]if(any(shift!=0))g.fibres=material(p-float3(shift,0));
    g.age=sqrt(dot(g.fibres,g.fibres)+.0004);
    g.normal=normal;g.flow=flow;
    [loop]for(int i=0;i<int(count);i++){
        float3 v=p-roots[i].xyz,axis=limbs[i].xyz;
        float along=dot(v,axis),radius=roots[i].w;
        float3 delta=v-axis*max(along,0);
        float r=length(delta);
        float outer=stemRadius-radius+r;
        float w=saturate(.5+.5*(shell-outer)/width);
        shell=lerp(shell,outer,w)-width*w*(1-w);
        float plane=dot(v-axis*cuts[i].w,cuts[i].xyz);
        if(w>0)g.mask=min(g.mask,max(shell-g.offset,stemRadius+plane));

        float station=along*length(axis.xy);
        float t=station/stemRadius;
        float root=fade5(t/.35);
        if(root<=0)continue;
        float taper=.50+.50*fade5(t);
        float radial=sqrt(dot(delta,delta)+.0004);
        float base=joinAge(station-radius*taper,stemRadius-radius,width*.65).x;
        float age=base+radial/taper;
        float span=radius*taper;
        float support=root*fade5((2.55*span+.6*width-radial)/(1.45*span+.6*width));
        float2 joined=joinAge(g.age,age,max(1.05*span,width));
        float weight=support*joined.y;
        g.age=lerp(g.age,joined.x,support);
        g.normal=lerp(g.normal,delta/radial,weight);
        g.flow=lerp(g.flow,axis,weight);
        float4 slot=lerp(float4(0,0,0,0),weight,float4((i&3)==0,(i&3)==1,(i&3)==2,(i&3)==3));
        if(i<4)g.firstFour+=slot;
        else if(i<8)g.middleFour+=slot;
        else g.lastFour+=slot;
    }
    return g;
}
float growthLoss(Growth g){return ringLoss(g.age);}
float growthHardness(Growth g){return hardness(g.age);}
float3x3 frameAt(float3 p,out float radialSquared) {
    float2 stemUV=material(p),u=fibreAt(p);
    float3 gu=0,gv=0;
    [loop]for(int k=0;k<3;k++){
        float3 unit=float3(k==0,k==1,k==2);
        float2 partial=deriv(p,.005*unit);
        gu+=unit*partial.x;
        gv+=unit*partial.y;
    }
    float3 stemL=normalize(cross(gu,gv));
    float r=length(u);
    Growth g=growth(p,stemUV,(gu*u.x+gv*u.y)/sqrt(r*r+.0004),stemL);
    float3 L=normalize(g.flow);
    float3 radial=g.normal-L*dot(g.normal,L);
    float mag=dot(radial,radial);
    radialSquared=mag;
    float3 R=mag<1e-12?normalize(cross(L,abs(L.x)<.8?float3(1,0,0):float3(0,1,0))):normalize(radial);
    return float3x3(L,R,cross(L,R));
}
float3x3 axes(float3 p){float radialSquared;return frameAt(p,radialSquared);}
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
        float turn=.13*sin(3*f.x+f.z+grainShape.z)*(x-f.y)
                  +.043*sin(.83*x+.19*depth+k+grainShape.z);
        result=max(result,min(x-tip,min(extent-abs(depth),width-abs(across-turn))));
    }
    return result;
}
// A chord slices through to both edges. A chip is bounded by two rays and a short chord near the rim.
float notch(float2 xy,float4 cut){
    float2 local=float2(dot(xy,cut.xy),dot(xy,float2(-cut.y,cut.x)));
    if(cut.z>=0)return local.x-stemRadius+cut.z;
    float width=-cut.z/stemRadius;
    float slope=.46*width;
    float sides=(slope*local.x-abs(local.y))*rsqrt(1+slope*slope);
    float back=local.x-stemRadius*(1-clamp(.50*width,.10,.46));
    return min(sides,back);
}
bool chopped(){return trimMode==1 || trimMode==3;}
bool pointed(){return trimMode>=2;}
float untrimmed(float3 p,float2 uv,Growth g){
    return max(max(-p.z,p.z-stemLength),max(g.mask-stemRadius,splitField(uv,p.z)));
}
float oldBlade(float3 p){
    bool lower=p.z<.5*stemLength;
    float inward=lower?p.z:stemLength-p.z;
    float2 xy=p.xy-centre(lower?0:stemLength);
    float cut=-1e4;
    [loop]for(int i=0;i<int(chopCount);i++){
        float4 c=lower?bottomStrikes[i]:strikes[i];
        cut=max(cut,min(min(c.w,.44*stemLength)-inward,notch(xy,c)));
    }
    return cut;
}
// x is the vertical projection, y the signed cutting field. The gap
// between the closest planes (z) identifies exposed facet seams.
float3 pointField(float2 xy,float plane){
    float2 q=xy-tip.xy;
    float height=max(0,tip.z+dot(q,tipSlope.xy));
    float field=(plane+height)*tipSlope.z,second=-1e4;
    [loop]for(int i=0;i<int(facetCount);i++){
        float4 c=facets[i];
        float run=dot(q,c.xy),h=run*c.z+c.w;
        float facet=(plane+h)*rsqrt(1+c.z*c.z);
        height=max(height,h);
        second=max(second,min(field,facet));
        field=max(field,facet);
        float4 hit=slips[i];
        if(hit.x>0){
            // Two inward-leaning half planes meet at the strike knee.
            float rise=plane+hit.x,across=dot(q,strikeDirs[i].xy)-hit.y;
            float entry=(rise+across*hit.w)*rsqrt(1+hit.w*hit.w);
            float wall=(across+hit.z*rise)*rsqrt(1+hit.z*hit.z);
            float chip=min(entry,wall);
            second=max(second,min(field,chip));
            field=max(field,chip);
            height=max(height,hit.x+min(across*hit.w,across/hit.z));
        }
    }
    return float3(min(height,.72*stemLength),min(field,plane+.72*stemLength),field-second);
}
float blade(float3 p){
    return pointField(p.xy-centre(stemLength),p.z-stemLength).y;
}
float trimDepth(float2 xy,bool lower){
    float depth=0;
    if(chopped()){
        [loop]for(int i=0;i<int(chopCount);i++){
            float4 c=lower?bottomStrikes[i]:strikes[i];
            if(notch(xy,c)>=0)depth=max(depth,min(c.w,.44*stemLength));
        }
    }
    if(!lower && pointed())depth=max(depth,pointField(xy,0).x);
    return min(.72*stemLength,depth);
}
float sideCuts(float3 p,float d);
float beforePeeling(float3 p,float2 uv,Growth g){
    float d=untrimmed(p,uv,g);
    // Straight saw planes in world space. Keep the parent tree's material
    // coordinates so exposed fibres and knots age along their original axes.
    if(sawn>0){
        float2 delta=p.xy-board.xy;
        float2 u=float2(cos(radians(sawAngle)),sin(radians(sawAngle)));
        float2 q=abs(float2(dot(delta,u),dot(delta,float2(-u.y,u.x))))-.5*board.zw;
        d=max(d,max(q.x,q.y));
    }
    if(chopped())d=max(d,oldBlade(p));
    return sideCuts(p,d);
}
float sideCuts(float3 p,float d){
    // Cut into the original stem before aging. The two planes meet at
    // the deepest line. A square stop or another slope returns to air.
    [loop]for(int i=0;i<int(slashCount);i++){
        float4 mark=slashes[i];
        if(abs(p.z-mark.z)>bevels[i].w)continue;
        float2 delta=p.xy-anchors[i].xy;
        float radial=dot(delta,mark.xy);
        if(radial<-.8)continue;
        float axial=(p.z-mark.z-dot(delta,float2(-mark.y,mark.x))*mark.w)*bevels[i].z;
        float ramp=(radial*bevels[i].x-axial)*bevels[i].y;
        float stop=anchors[i].z>0?(radial*anchors[i].z+axial)*anchors[i].w:axial*anchors[i].w;
        d=max(d,min(ramp,stop));
    }
    return d;
}
float stock(float3 p,float2 uv,Growth g){
    float d=beforePeeling(p,uv,g);
    return pointed()?max(d,blade(p)):d;
}

// Pointing follows the heavy weathering pass.

Texture3D<float2> wood:register(t2);
SamplerState linearClamp:register(s0);
bool aging(){return weatherOn>0 && weatherDepth>0 && passes>0;}
float2 voxel(float3 p){
    uint w,h,d;wood.GetDimensions(w,h,d);
    return wood.SampleLevel(linearClamp,(p-float3(0,0,exportPitch>0?weatherCentre:.5*stemLength))/(voxelPitch*float3(w,h,d))+.5,0);
}
// Use the original bundle susceptibility even on a newly exposed hard
// band. The strongest fibre loss is at a junction of two cutting planes.
float finishLoss(float3 p,float2 uv,Growth g,float seamGap){
    if(cutWear<=0)return 0;
    float soft=1-growthHardness(g);
    float ring=wearOn*min(.42,wearDepth)*(.08+.92*resistance*soft);
    float weak;
    if(aging()){
        weak=smoothstep(.22,2.1,voxel(p).y);
    }else{
        float2 r=float2(.8*uv.x-.6*uv.y,.6*uv.x+.8*uv.y);
        float3 bundle=noise3(float3(r*1.63,p.z*.064)+float3(.71,.17,.37)*seed);
        weak=smoothstep(-.16,.60,bundle.x+.16*bundle.y);
    }
    float seam=1-smoothstep(.02,.58,seamGap);
    float fibres=(.035+.15*weak)*(.78+.22*soft)+seam*(.04+.23*weak);
    return cutWear*min(.58,ring+fibres);
}
// Tensor-product cubic B-spline reconstruction. Pair adjacent weights
// so eight hardware trilinear samples evaluate all 64 coefficients.
// Only filter the peeled field. Saw and point planes remain analytic.
float smoothWear(float3 p){
    uint w,h,d;wood.GetDimensions(w,h,d);
    float3 dims=float3(w,h,d);
    float3 pos=(p-float3(0,0,weatherCentre))/voxelPitch+.5*dims-.5;
    float3 base=floor(pos),t=pos-base,s=1-t;
    float3 a=s*s*s/6,b=(4-6*t*t+3*t*t*t)/6;
    float3 c=(4-6*s*s+3*s*s*s)/6,e=t*t*t/6;
    float3 lo=(base-.5+b/(a+b))/dims,hi=(base+1.5+e/(c+e))/dims;
    float3 weight=c+e;
    float result=0;
    [unroll]for(int i=0;i<8;i++){
        float3 bit=float3(i&1,(i>>1)&1,i>>2);
        float3 k=lerp(1-weight,weight,bit);
        result+=k.x*k.y*k.z*wood.SampleLevel(linearClamp,lerp(lo,hi,bit),0).x;
    }
    return result;
}
float worn(float3 p,float2 uv,Growth g){
    float d=beforePeeling(p,uv,g);
    if(d>1)return d;
    d+=growthLoss(g)*smoothstep(-wearDepth-.5,-wearDepth,d);
    if(aging()){
        float raw=voxel(p).x;
        if(exportPitch>0 && abs(raw)<1.49)raw=lerp(raw,smoothWear(p),.86);
        float v=raw*voxelPitch;
        if(v> -1.49*voxelPitch)d=max(d,v);
    }
    if(pointed()){
        float3 face=pointField(p.xy-centre(stemLength),p.z-stemLength);
        float cut=face.y;
        if(abs(cut)<.65)cut+=finishLoss(p,g.fibres,g,face.z);
        d=max(d,cut);
    }
    return d;
}

float4 ps(float4 pos:SV_Position):SV_Target {
    if(inspect>1){
        uint s=72*uint(gridScale);
        float3 v;
        if(inspect==3){
            s=uint(size); // tight export bounds, same world-space pitch
            uint2 pixel=uint2(pos.xy);
            float2 xy=float2(pixel%s)-(.5*s-.5);
            float layer=firstSlice+pixel.x/s+8*(pixel.y/s);
            v=float3(xy*transverseScale/gridScale,(layer-1.5)*stemLength/(100*axialScale))*.625;
        }else{
            uint j=uint(pos.x)+(uint(pos.y)%uint(gridScale))*72*s;
            v=float3((float2(j%s,j/s)-(.5*s-.5))/gridScale,floor(pos.y/gridScale)-1.5)*.625;
            v*=float3(transverseScale,transverseScale,stemLength/(100*axialScale));
        }
        if(inspect==3 && sawn>0){
            float2 u=float2(cos(radians(sawAngle)),sin(radians(sawAngle)));
            float2 q=v.xy-board.xy;
            float2 outside=abs(float2(dot(q,u),dot(q,float2(-u.y,u.x))))-.5*board.zw;
            float clearance=max(outside.x,outside.y);
            if(clearance>2*transverseScale/gridScale)return clearance;
        }
        float2 coord=material(v);
        return worn(v,coord,growth(v,coord,0,0));
    }
    float3 pp=world(probe);
    float2 probeUV=material(pp);
    float probeDistance=worn(pp,probeUV,growth(pp,probeUV,0,0));
    if(inspect>0){
        float radialSquared;
        float3x3 F=frameAt(pp,radialSquared);
        float confidence=smoothstep(0,.01,radialSquared);
        // Where radial orientation vanishes, use equal transverse eigenvalues.
        float3x3 A=tensor(F,float3(1,.375+.125*confidence,.375-.125*confidence));
        int j=int(pos.x);
        // Spare probe channels for checking fibre transport and radial degeneracy.
        float2 uv=fibreAt(pp);
        float info=j==5?radialSquared:(j==4?uv.y:(j==3?uv.x:stemRadius+probeDistance));
        return float4(j<3 ? F[min(j,2)] : A[max(0,j-3)],info);
    }
    float2 xy=((pos.xy/size-.5)/detailZoom+float2(panX,panY))*float2(30,-30)*max(.62,scaleXY);
    float3 p=world(xy);
    float2 uv=material(p);
    Growth g=growth(p,uv,0,0);
    float r=g.age, px=30*max(.62,scaleXY)/(size*detailZoom);
    float2 lines=abs(frac(xy+.5)-.5);
    float3 col=float3(.988,.984,.96)-.06*(1-smoothstep(0,px,min(lines.x,lines.y)));
    col-=.09*(1-smoothstep(0,px,min(abs(xy.x),abs(xy.y))));
    float phase=ringPhase(r);
    float aa=max(.01,.5*fwidth(phase));
    float distance=inspect<0?g.mask-stemRadius:worn(p,uv,g);
    float edge=max(.001,.65*fwidth(distance));
    float original=stock(p,uv,g);
    float lineWidth=fwidth(original);
    if(distance<edge && inSpan(p)){
        float d=frac(phase);
        float3 ring=ringAt(r);
        float stripe=lerp(ringHard(ring,aa*ring.y),hardWidth/ring.y,smoothstep(.18,.5,aa));

        float ray=noise3(float3(g.fibres*1.45,p.z*.06)+seed).x;
        float noise=frac(52.982*frac(dot(pos.xy,float2(.06711,.005837))));
        float t=.82-.30*d-.38*stripe+.07*sin(12*phase)-.095*ray+.05*cos(3.1*phase)+.09*(noise-.5);
        float3 tint=lerp(float3(.19,.19,.19),float3(.96,.96,.96),t);
        if(tiltMode>0)tint=lerp(float3(.10,.10,.10),float3(.88,.88,.88),saturate(length(axes(p)[0].xy)*3));
        col=lerp(tint,col,smoothstep(-edge,edge,distance));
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
    if(inspect>=0 && length(q)<3.2 && probeDistance<=0){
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
    float diffuse=saturate(dot(n,normalize(float3(-.64,.72,.56))));
    float spec=pow(saturate(dot(n,normalize(float3(-.32,.36,1)))),22);
    float3 pigment=.78;
    float3 c=pigment*(.43+.61*diffuse)+.11*spec+.045*n.y;
    if(trace>0) c=lerp(c,float3(.05,.05,.05),1-smoothstep(.12,.28,abs(i.plane)));
    return float4(c,1);
}
