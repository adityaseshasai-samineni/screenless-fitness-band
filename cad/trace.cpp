// Small path tracer for the product pictures. Build: g++ -O3 -march=native -ffast-math -fopenmp trace.cpp -o trace
// Usage: trace scene.bin out.ppm   (scene.bin is written by render.py)
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <numeric>
struct V{float x,y,z;V(float a=0,float b=0,float c=0):x(a),y(b),z(c){}};
static V operator+(V a,V b){return V(a.x+b.x,a.y+b.y,a.z+b.z);} static V operator-(V a,V b){return V(a.x-b.x,a.y-b.y,a.z-b.z);}
static V operator*(V a,float s){return V(a.x*s,a.y*s,a.z*s);} static V operator*(V a,V b){return V(a.x*b.x,a.y*b.y,a.z*b.z);}
static float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;} static V cross(V a,V b){return V(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static V nrm(V a){return a*(1.f/std::sqrt(dot(a,a)+1e-20f));}
struct Rng{uint64_t s;float operator()(){s^=s<<13;s^=s>>7;s^=s<<17;return ((s*0x2545F4914F6CDD1DULL)>>40)*(1.f/16777216.f);}};
struct Mat{float r,g,b,rough,metal,kind,emit,spec;};          // kind 0 solid, 1 clear plate, 2 woven strap, 3 glow
struct Tri{V p[3],n[3];float uv[6];int m;};
struct Node{V lo,hi;int a,n;};                                  // n>0: leaf, triangles a..a+n; else children a, a+1
static std::vector<Tri> T;static std::vector<Node> N;static std::vector<Mat> M;
struct Head{int32_t nt,nm,w,h,spp,ortho,ground,pad;float eye[3],at[3],up[3],fov,gz,bg[3],expo;} H;
static void bound(int i){Node&n=N[i];n.lo=V(1e9,1e9,1e9);n.hi=V(-1e9,-1e9,-1e9);for(int k=n.a;k<n.a+n.n;k++)for(V p:T[k].p){n.lo=V(std::min(n.lo.x,p.x),std::min(n.lo.y,p.y),std::min(n.lo.z,p.z));n.hi=V(std::max(n.hi.x,p.x),std::max(n.hi.y,p.y),std::max(n.hi.z,p.z));}}
static float ax(V v,int a){return a==0?v.x:a==1?v.y:v.z;}
static float area(V d){return d.x*d.y+d.y*d.z+d.z*d.x;}
static void split(int i){
  int a=N[i].a,n=N[i].n;if(n<=4)return;float best=1e30f;int bax=-1;float bpos=0;V cl(1e9,1e9,1e9),ch(-1e9,-1e9,-1e9);
  auto cen=[](const Tri&t){return (t.p[0]+t.p[1]+t.p[2])*(1.f/3);};
  for(int k=a;k<a+n;k++){V c=cen(T[k]);cl=V(std::min(cl.x,c.x),std::min(cl.y,c.y),std::min(cl.z,c.z));ch=V(std::max(ch.x,c.x),std::max(ch.y,c.y),std::max(ch.z,c.z));}
  const int B=16;
  for(int x=0;x<3;x++){float l=ax(cl,x),w=ax(ch,x)-l;if(w<1e-6f)continue;struct Bin{V lo{1e9,1e9,1e9},hi{-1e9,-1e9,-1e9};int n=0;}b[B];
    auto grow=[](Bin&q,V lo,V hi,int c){q.lo=V(std::min(q.lo.x,lo.x),std::min(q.lo.y,lo.y),std::min(q.lo.z,lo.z));q.hi=V(std::max(q.hi.x,hi.x),std::max(q.hi.y,hi.y),std::max(q.hi.z,hi.z));q.n+=c;};
    for(int k=a;k<a+n;k++){int q=std::min(B-1,(int)((ax(cen(T[k]),x)-l)/w*B));for(V p:T[k].p)grow(b[q],p,p,0);b[q].n++;}
    for(int s=1;s<B;s++){Bin L,R;for(int q=0;q<B;q++)if(b[q].n)grow(q<s?L:R,b[q].lo,b[q].hi,b[q].n);if(!L.n||!R.n)continue;float c=L.n*area(L.hi-L.lo)+R.n*area(R.hi-R.lo);if(c<best){best=c;bax=x;bpos=l+w*s/B;}}}
  if(bax<0||best>=n*area(N[i].hi-N[i].lo))if(n<=12||bax<0)return;
  int mid=std::partition(T.begin()+a,T.begin()+a+n,[&](const Tri&t){return ax(cen(t),bax)<bpos;})-T.begin();if(mid==a||mid==a+n)return;
  int c=N.size();N.push_back({V(),V(),a,mid-a});N.push_back({V(),V(),mid,a+n-mid});N[i].a=c;N[i].n=0;bound(c);bound(c+1);split(c);split(c+1);}
struct Hit{float t,u,v;int k;};
static bool hit(V o,V d,Hit&h){h.t=1e9;h.k=-1;V iv(1/(d.x==0?1e-12f:d.x),1/(d.y==0?1e-12f:d.y),1/(d.z==0?1e-12f:d.z));int st[64],sp=0;st[sp++]=0;
  auto box=[&](const Node&n){V a=(n.lo-o)*iv,b=(n.hi-o)*iv;float t0=std::max(std::max(std::min(a.x,b.x),std::min(a.y,b.y)),std::max(std::min(a.z,b.z),0.f)),t1=std::min(std::min(std::max(a.x,b.x),std::max(a.y,b.y)),std::min(std::max(a.z,b.z),h.t));return t0<=t1?t0:1e30f;};
  while(sp){const Node&n=N[st[--sp]];if(box(n)>=1e29f)continue;
    if(n.n){for(int k=n.a;k<n.a+n.n;k++){const Tri&t=T[k];V e1=t.p[1]-t.p[0],e2=t.p[2]-t.p[0],p=cross(d,e2);float det=dot(e1,p);if(std::fabs(det)<1e-12f)continue;float inv=1/det;V s=o-t.p[0];float u=dot(s,p)*inv;if(u<0||u>1)continue;V q=cross(s,e1);float v=dot(d,q)*inv;if(v<0||u+v>1)continue;float r=dot(e2,q)*inv;if(r>1e-4f&&r<h.t)h={r,u,v,k};}}
    else{float a=box(N[n.a]),b=box(N[n.a+1]);if(a<b){if(b<1e29f)st[sp++]=n.a+1;if(a<1e29f)st[sp++]=n.a;}else{if(a<1e29f)st[sp++]=n.a;if(b<1e29f)st[sp++]=n.a+1;}}}
  return h.k>=0;}
static float sm(float a,float b,float x){x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3-2*x);}
// studio: soft grey room, large light overhead, tall strip on the left, narrow rim light behind right
static V env(V d){float s=.38f+.22f*d.z;
  float top=sm(.62f,.74f,d.z)*3.1f;
  V l=nrm(V(-.86f,-.34f,.32f));float a=std::fabs(dot(d,nrm(cross(V(0,0,1),l)))),b=std::fabs(d.z-l.z);float strip=dot(d,l)>0?(1-sm(.20f,.27f,a))*(1-sm(.42f,.52f,b))*4.2f:0;
  V r=nrm(V(.75f,.60f,.30f));a=std::fabs(dot(d,nrm(cross(V(0,0,1),r))));b=std::fabs(d.z-r.z);float rim=dot(d,r)>0?(1-sm(.13f,.19f,a))*(1-sm(.40f,.5f,b))*5.0f:0;
  return V(s,s,s*1.02f)+V(1,.985f,.96f)*top+V(1,.99f,.97f)*strip+V(.95f,.98f,1.03f)*rim;}
static void onb(V n,V&t,V&b){t=nrm(std::fabs(n.z)<.99f?cross(V(0,0,1),n):cross(V(1,0,0),n));b=cross(n,t);}
static V cosd(V n,Rng&r){float a=6.2831853f*r(),q=r(),s=std::sqrt(q);V t,b;onb(n,t,b);return nrm(t*(s*std::cos(a))+b*(s*std::sin(a))+n*std::sqrt(1-q));}
static float E0=1;
struct G{V n,c;float z;};
static V trace(V o,V d,Rng&r,G&g0){V th(1,1,1),L;g0={V(0,0,0),V(1,1,1),4000};V bg(H.bg[0],H.bg[1],H.bg[2]);bool cam=true;
  for(int bounce=0;bounce<7;bounce++){Hit h;bool ok=hit(o,d,h);
    if(H.ground&&d.z<-1e-6f){float t=(H.gz-o.z)/d.z;if(t>1e-3f&&(!ok||t<h.t)){V p=o+d*t;if(!cam)return L+th*bg*.75f;g0={V(0,0,1),V(1,1,1),t};
      float fr=.03f+.6f*std::pow(1+d.z,5.f);V n(0,0,1);bool refl=r()<.14f;V q=refl?nrm(V(d.x,d.y,-d.z)+cosd(n,r)*.10f):cosd(n,r);Hit g;bool gh=hit(p+n*1e-3f,q,g);
      if(refl){if(!gh)return L+th*bg;const Tri&k=T[g.k];const Mat&m=M[k.m];V c(m.r,m.g,m.b);return L+th*(bg*(1-fr*1.6f)+c*(fr*.9f));}
      if(!gh){float v=(env(q).x)/E0;return L+th*bg*v;}
      const Mat&m=M[T[g.k].m];float f=.10f;return L+th*bg*V(m.r,m.g,m.b)*f*2.f;}}
    if(!ok){if(cam)return L+th*bg;return L+th*env(d);}
    const Tri&t=T[h.k];const Mat&m=M[t.m];V p=o+d*h.t;float w=1-h.u-h.v;V n=nrm(t.n[0]*w+t.n[1]*h.u+t.n[2]*h.v),gn=nrm(cross(t.p[1]-t.p[0],t.p[2]-t.p[0]));
    if(dot(t.n[0],t.n[1])>.99999f&&dot(t.n[0],t.n[2])>.99999f){gn=nrm(t.n[0]);p=p-gn*dot(p-t.p[0],gn);}   // flat face: very thin triangles give a poor normal and distance
    if(dot(gn,d)>0)gn=gn*-1;if(dot(n,gn)<0)n=n*-1;
    V c(m.r,m.g,m.b);
    if(cam&&m.kind==3)g0={n,V(1,1,1),h.t+50};
    if(m.kind==3)return L+th*c*m.emit;
    if(m.kind==1){float co=std::fabs(dot(n,d)),f=.04f+.96f*std::pow(1-co,5.f);if(r()<f){d=nrm(d-n*(2*dot(n,d)));o=p+gn*1e-3f;}else{th=th*c;o=p-gn*1e-3f;}continue;}
    if(m.kind==2){float u=t.uv[0]*w+t.uv[2]*h.u+t.uv[4]*h.v,v=t.uv[1]*w+t.uv[3]*h.u+t.uv[5]*h.v;const float P=.50f;float a=u/P,b=v/P;int ia=(int)std::floor(a),ib=(int)std::floor(b);float fa=a-ia-.5f,fb=b-ib-.5f;bool warp=(ia+ib)&1;V tt,bb;onb(n,tt,bb);tt=nrm(V(0,1,0)-n*dot(n,V(0,1,0)));bb=cross(n,tt);
      float x=warp?fa:fb,y=warp?fb:fa;n=nrm(n+(warp?bb:tt)*(x*.95f)+(warp?tt:bb)*(y*.35f));float e=std::max(std::fabs(fa),std::fabs(fb));c=c*(1-.55f*sm(.33f,.5f,e))*(warp?1.f:.90f);}
    if(cam)g0={n,m.metal>.5f?V(1,1,1):c+V(.02f,.02f,.02f),h.t};
    float a=std::max(.02f,m.rough*m.rough);float co=std::max(1e-3f,-dot(n,d));V F0=V(m.spec,m.spec,m.spec)*(1-m.metal)+c*m.metal;float f=std::pow(1-co,5.f);V F=F0+(V(1,1,1)-F0)*(f*(1-.75f*m.rough));float ps=std::clamp((F.x+F.y+F.z)/3,.05f,1.f);if(m.metal>.5f)ps=1;
    if(r()<ps){float q=r(),ph=6.2831853f*r(),ct=std::sqrt((1-q)/(1+(a*a-1)*q)),s=std::sqrt(std::max(0.f,1-ct*ct));V tt,bb;onb(n,tt,bb);V hh=nrm(tt*(s*std::cos(ph))+bb*(s*std::sin(ph))+n*ct);V dn=nrm(d-hh*(2*dot(d,hh)));if(dot(dn,gn)<=0)return L;th=th*F*(1/ps);d=dn;}
    else{V dn=cosd(n,r);if(dot(dn,gn)<=0)return L;th=th*c*(1/(1-ps))*(V(1,1,1)-F);d=dn;}
    o=p+gn*1e-3f;cam=false;
    if(bounce>2){float q=std::min(.95f,std::max(th.x,std::max(th.y,th.z)));if(r()>q)return L;th=th*(1/q);}}
  return L;}
int main(int argc,char**v){FILE*f=fopen(v[1],"rb");if(!f||fread(&H,sizeof H,1,f)!=1)return 1;M.resize(H.nm);T.resize(H.nt);if(fread(M.data(),sizeof(Mat),H.nm,f)!=(size_t)H.nm||fread(T.data(),sizeof(Tri),H.nt,f)!=(size_t)H.nt)return 1;fclose(f);
  N.reserve(2*H.nt+2);N.push_back({V(),V(),0,H.nt});bound(0);split(0);
  {Rng r{88172645463325252ULL};double s=0;for(int i=0;i<400000;i++)s+=env(cosd(V(0,0,1),r)).x;E0=s/400000;}
  V e(H.eye[0],H.eye[1],H.eye[2]),at(H.at[0],H.at[1],H.at[2]),n=nrm(e-at),x=nrm(cross(V(H.up[0],H.up[1],H.up[2]),n)),y=cross(n,x);std::vector<float> I(H.w*H.h*3);std::vector<V> C(H.w*H.h),Gn(H.w*H.h),Gc(H.w*H.h);std::vector<float> Gz(H.w*H.h),Va(H.w*H.h),Al(H.w*H.h);float k=H.ortho?H.fov/H.h:2*std::tan(H.fov*.00872665f)/H.h;
  #pragma omp parallel for schedule(dynamic,4)
  for(int j=0;j<H.h;j++)for(int i=0;i<H.w;i++){Rng r{(uint64_t)(j*H.w+i+1)*0x9E3779B97F4A7C15ULL};for(int q=0;q<8;q++)r();V s,sn,sc;float sz=0,l1=0,l2=0,cov=0;
    for(int q=0;q<H.spp;q++){float a=(i+r()+(r()-.5f)*.6f-H.w*.5f)*k,b=(H.h*.5f-j-r()-(r()-.5f)*.6f)*k;V o=e,d;if(H.ortho){o=e+x*a+y*b;d=n*-1;}else d=nrm(x*a+y*b-n);G g0;V l=trace(o,d,r,g0);sn=sn+g0.n;sc=sc+g0.c;sz+=std::min(g0.z,400.f);cov+=g0.z<3000;float m=std::max(l.x,std::max(l.y,l.z));if(m>5)l=l*(5/m);if(m==m){s=s+l;float y=(l.x+l.y+l.z)/3;l1+=y;l2+=y*y;}}
    float k1=1.f/H.spp;int q=j*H.w+i;C[q]=s*k1;Gn[q]=sn*k1;Gc[q]=sc*k1;Gz[q]=sz*k1;Al[q]=cov*k1;Va[q]=std::max(0.f,l2*k1-l1*k1*l1*k1)*k1;}
  // remove the grain: smooth only the light (picture / surface colour), never across edges of shape, colour or distance
  std::vector<V> A(C.size()),B(C.size());for(size_t q=0;q<C.size();q++){V c=Gc[q];A[q]=V(C[q].x/c.x,C[q].y/c.y,C[q].z/c.z);float m=(c.x+c.y+c.z)/3;Va[q]/=m*m;}
  {std::vector<float> t(Va);
   #pragma omp parallel for
   for(int y=0;y<H.h;y++)for(int x=0;x<H.w;x++){float a=0,n=0;for(int v1=-3;v1<=3;v1++)for(int u=-3;u<=3;u++){int X=x+u,Y=y+v1;if(X<0||Y<0||X>=H.w||Y>=H.h)continue;a+=t[Y*H.w+X];n++;}Va[y*H.w+x]=a/n;}}
  const float K[3]={.375f,.25f,.0625f};
  for(int it=0;it<5;it++){int st=1<<it;std::vector<float> W2(Va);
    #pragma omp parallel for schedule(dynamic,8)
    for(int y=0;y<H.h;y++)for(int x=0;x<H.w;x++){int q=y*H.w+x;V a=A[q],s2;float ws=0,vs=0,la=(a.x+a.y+a.z)/3,sl=1.f/(3.2f*std::sqrt(Va[q])+1e-4f);
      for(int v1=-2;v1<=2;v1++)for(int u=-2;u<=2;u++){int X=x+u*st,Y=y+v1*st;if(X<0||Y<0||X>=H.w||Y>=H.h)continue;int p=Y*H.w+X;V dn=Gn[q]-Gn[p],dc=Gc[q]-Gc[p],b=A[p];float dz=std::fabs(Gz[q]-Gz[p])/(1.2f*st*.12f+.25f);
        float w=K[std::abs(u)]*K[std::abs(v1)]*std::exp(-dot(dn,dn)*70-dot(dc,dc)*300-dz-std::fabs(la-(b.x+b.y+b.z)/3)*sl);s2=s2+b*w;vs+=Va[p]*w*w;ws+=w;}
      B[q]=s2*(1/ws);W2[q]=vs/(ws*ws);}
    A.swap(B);Va.swap(W2);}
  for(size_t q=0;q<C.size();q++){V l=A[q]*Gc[q];I[q*3]=l.x;I[q*3+1]=l.y;I[q*3+2]=l.z;}
  if(argc>3){FILE*a=fopen(v[3],"wb");fprintf(a,"P5\n%d %d\n255\n",H.w,H.h);for(float x:Al)fputc((int)(x*255+.5f),a);fclose(a);}
  FILE*g=fopen(v[2],"wb");fprintf(g,"P6\n%d %d\n255\n",H.w,H.h);for(size_t q=0;q<I.size();q++){float u=I[q]*H.expo;u=u<.7f?u:.7f+.3f*(1-std::exp(-(u-.7f)/.3f));u=std::pow(std::clamp(u,0.f,1.f),1/2.2f);fputc((int)(u*255+.5f),g);}fclose(g);printf("%d triangles, %dx%d, %d samples\n",H.nt,H.w,H.h,H.spp);}
