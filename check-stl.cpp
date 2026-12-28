#include <cstdio>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstring>
struct Point{float x,y,z;};
struct Edge{Point a,b;int sign;};
int main(int argc,char** argv){
 for(int i=1;i<argc;i++){
  FILE* f=fopen(argv[i],"rb");if(!f)return 2;
  fseek(f,80,0);unsigned n;fread(&n,4,1,f);
  std::vector<Edge> v;v.reserve(3*n);double vol=0;
  for(unsigned j=0;j<n;j++){
   Point p[4];unsigned short tag;
   if(fread(p,12,4,f)!=4||!fread(&tag,2,1,f))return 3;
   Point a=p[1],b=p[2],c=p[3];
   vol+=(a.x*(double(b.y)*c.z-double(b.z)*c.y)+a.y*(double(b.z)*c.x-double(b.x)*c.z)+a.z*(double(b.x)*c.y-double(b.y)*c.x))/6;
   for(int k=0;k<3;k++){
    Edge e={p[k+1],p[(k+1)%3+1],1};
    if(memcmp(&e.a,&e.b,12)>0){std::swap(e.a,e.b);e.sign=-1;}
    v.push_back(e);
   }
  }
  std::sort(v.begin(),v.end(),[](auto& a,auto& b){return memcmp(&a,&b,24)<0;});
  int open=0,bad=0,flip=0;
  for(size_t j=0;j<v.size();){
   size_t end=j+1;while(end<v.size()&&!memcmp(&v[j],&v[end],24))end++;
   if(end-j==1)open++;else if(end-j>2)bad++;else if(v[j].sign==v[j+1].sign)flip++;
   j=end;
  }
  printf("%s %u triangles, volume %.3f, open %d nonmanifold %d winding %d\n",argv[i],n,vol,open,bad,flip);
  fclose(f);
 }
}
