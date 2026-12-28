// rec.exe out.wav seconds: records what the speakers play (WASAPI loopback)
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#pragma comment(lib,"ole32.lib")
int main(int c,char**v){ CoInitializeEx(0,0);
 IMMDeviceEnumerator*e;IMMDevice*d;IAudioClient*a;IAudioCaptureClient*r;WAVEFORMATEX*w;
 if(CoCreateInstance(__uuidof(MMDeviceEnumerator),0,CLSCTX_ALL,__uuidof(IMMDeviceEnumerator),(void**)&e))return 1;
 if(e->GetDefaultAudioEndpoint(eRender,eConsole,&d))return 2; if(d->Activate(__uuidof(IAudioClient),CLSCTX_ALL,0,(void**)&a))return 3;
 a->GetMixFormat(&w); if(a->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,10000000,0,w,0))return 4;
 a->GetService(__uuidof(IAudioCaptureClient),(void**)&r); FILE*f=fopen(v[1],"wb"); int ch=w->nChannels; int hdr[2]={(int)w->nSamplesPerSec,ch}; fwrite(hdr,4,2,f);
 a->Start(); ULONGLONG s=GetTickCount64(),end=s+atoi(v[2])*1000ull; long long n=0;
 while(GetTickCount64()<end){Sleep(20);UINT32 p;while(!r->GetNextPacketSize(&p)&&p){BYTE*b;UINT32 k;DWORD g;r->GetBuffer(&b,&k,&g,0,0);
  if(g&AUDCLNT_BUFFERFLAGS_SILENT){std::vector<float>z(k*ch);fwrite(z.data(),4,z.size(),f);}else fwrite(b,w->nBlockAlign,k,f);n+=k;r->ReleaseBuffer(k);}}
 printf("%lld frames, %d Hz, %d channels, %d bits\n",n,hdr[0],ch,w->wBitsPerSample);fclose(f);}
