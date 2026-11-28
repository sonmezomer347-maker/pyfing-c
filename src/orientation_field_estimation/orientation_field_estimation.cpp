#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <iostream>
#include <fstream>
#include <vector>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace cv;
using namespace std;
static double quantile(const vector<unsigned char>& v,double p){double i=(v.size()-1)*p/100.;size_t a=floor(i),b=ceil(i);return v[a]+(i-a)*(v[b]-v[a]);}
static Mat strengths(double sigma,const Mat& x,const Mat& y,const Mat& z,const Mat& mask,Mat& n,Mat& d){int k=2*int(ceil(3*sigma))+1;Size sz(k,k);Mat a,b,sum,s;GaussianBlur(x,a,sz,0);GaussianBlur(y,b,sz,0);add(a,b,sum);subtract(a,b,n);GaussianBlur(z,d,sz,sigma);magnitude(n,d,s);divide(s,sum,s);s.setTo(0,sum==0);s.setTo(0,mask==0);return s;}
int main(int argc,char** argv){
#ifdef _WIN32
_setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
try{int w=0,h=0;string path;for(int i=1;i<argc;i++){string a=argv[i];if(i+1>=argc)throw runtime_error("Missing argument");string v=argv[++i];if(a=="-w"||a=="--width")w=stoi(v);else if(a=="-h"||a=="--height")h=stoi(v);else if(a=="-s"||a=="--segmentation")path=v;else throw runtime_error("Unknown argument");}if(w<=0||h<=0||path.empty())throw runtime_error("Width, height and segmentation required");Mat im(h,w,CV_8U),mask(h,w,CV_8U);auto bytes=static_cast<streamsize>(im.total());cin.read(reinterpret_cast<char*>(im.data),bytes);if(cin.gcount()!=bytes)throw runtime_error("Invalid input size");ifstream f(path,ios::binary);f.read(reinterpret_cast<char*>(mask.data),bytes);if(f.gcount()!=bytes)throw runtime_error("Invalid mask size");vector<unsigned char> v;for(size_t i=0;i<im.total();i++)if(mask.data[i])v.push_back(im.data[i]);if(v.empty())throw runtime_error("Empty mask");sort(v.begin(),v.end());double lo=quantile(v,19),hi=quantile(v,81);if(hi>lo)for(size_t i=0;i<im.total();i++)im.data[i]=static_cast<unsigned char>(clamp((im.data[i]-lo)*255/(hi-lo),0.,255.));GaussianBlur(im,im,Size(9,9),1.25);medianBlur(im,im,5);Mat gx,gy,x,y,z,n,d;Sobel(im,gx,CV_32F,1,0);Sobel(im,gy,CV_32F,0,1);gx.setTo(0,mask==0);gy.setTo(0,mask==0);multiply(gx,gx,x);multiply(gy,gy,y);multiply(gx,gy,z,-2);Mat s=strengths(27,x,y,z,mask,n,d);double sigma=43*(1-mean(s,mask)[0]);s=strengths(max(0.,sigma),x,y,z,mask,n,d);Mat angle;phase(n,d,angle);for(int j=0;j<h;j++)for(int i=0;i<w;i++)angle.at<float>(j,i)=fmod((angle.at<float>(j,i)+float(CV_PI))/2,float(CV_PI));cout.write(reinterpret_cast<const char*>(angle.data),bytes*sizeof(float));if(!cout)throw runtime_error("Output failed");return 0;}catch(const exception& e){cerr<<e.what()<<'\n';return 1;}}
