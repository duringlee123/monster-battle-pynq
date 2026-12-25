// Small sound mixer for the game window (Windows waveOut): overlapping voices, left/right position, small pitch changes,
// and music that steps back while something is being hit. Build: gcc -O2 -shared -static -o mixer.dll mixer.c -lwinmm
#include <windows.h>
#include <mmsystem.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define API __declspec(dllexport)
#define NB 4
#define FR 441                                          // 10 ms per buffer, 4 buffers: about 40 ms from key press to sound
typedef struct { short *d; int n; } snd_t; typedef struct { int s; double at, rate; float l, r; } voice_t;
static snd_t S[128]; static int ns; static voice_t V[24]; static int nv, mus=-1, mpos, running; static float mvol, mnow, duck=1, env;
static CRITICAL_SECTION cs; static HWAVEOUT dev; static HANDLE ev, th; static WAVEHDR H[NB]; static short B[NB][FR*2];
static float soft(float x){ float a=fabsf(x); if(a>.75f) a=.75f+.23f*tanhf((a-.75f)/.23f); return x<0?-a:a; }
API void mb_render(short *out, int frames){
    EnterCriticalSection(&cs);
    for(int i=0;i<frames;i++){
        float l=0,r=0; for(int k=0;k<nv;){ voice_t *v=&V[k]; snd_t *s=&S[v->s]; int p=(int)v->at; if(p+1>=s->n){ V[k]=V[--nv]; continue; } float f=(float)(v->at-p), x=(s->d[p]*(1-f)+s->d[p+1]*f)/32768.f; l+=x*v->l; r+=x*v->r; v->at+=v->rate; k++; }
        float a=fabsf(l)>fabsf(r)?fabsf(l):fabsf(r); env = a>env ? env+(a-env)*.05f : env*.99993f;            // follows the loudness of the effects, falls off in about a third of a second
        float want = env>.03f ? .45f : 1.f; duck += (want-duck)*(want<duck?.002f:.00012f); mnow += (mvol-mnow)*.0004f;
        if(mus>=0 && mnow>.0005f){ float x=S[mus].d[mpos]/32768.f*mnow*duck; l+=x; r+=x; if(++mpos>=S[mus].n) mpos=0; }
        out[2*i]=(short)(soft(l)*32767); out[2*i+1]=(short)(soft(r)*32767); }
    LeaveCriticalSection(&cs);
}
static DWORD WINAPI run(void *u){ (void)u; while(running){ WaitForSingleObject(ev,50); for(int i=0;i<NB;i++) if(H[i].dwFlags&WHDR_DONE){ mb_render(B[i],FR); H[i].dwFlags&=~(DWORD)WHDR_DONE; waveOutWrite(dev,&H[i],sizeof H[i]); } } return 0; }
API int mb_open(int silent){                            // silent = 1: no sound card, only mb_render (for tests)
    InitializeCriticalSection(&cs); ns=nv=0; mus=-1; duck=1; env=mnow=mvol=0; if(silent) return 0;
    WAVEFORMATEX w={WAVE_FORMAT_PCM,2,44100,44100*4,4,16,0}; ev=CreateEvent(0,0,0,0); if(waveOutOpen(&dev,WAVE_MAPPER,&w,(DWORD_PTR)ev,0,CALLBACK_EVENT)!=MMSYSERR_NOERROR){ dev=0; return -1; }
    for(int i=0;i<NB;i++){ memset(&H[i],0,sizeof H[i]); H[i].lpData=(char*)B[i]; H[i].dwBufferLength=sizeof B[i]; waveOutPrepareHeader(dev,&H[i],sizeof H[i]); H[i].dwFlags|=WHDR_DONE; }
    running=1; th=CreateThread(0,0,run,0,0,0); SetThreadPriority(th,THREAD_PRIORITY_TIME_CRITICAL); SetEvent(ev); return 0;
}
API int mb_add(const short *d, int n){ if(ns>=128||n<2) return -1; short *p=malloc((size_t)n*2); if(!p) return -1; memcpy(p,d,(size_t)n*2); S[ns].d=p; S[ns].n=n; return ns++; }        // mono, 44100 Hz
API int mb_play(int s, float vol, float pan, float rate){
    if(s<0||s>=ns) return -1; float a=(pan+1)*.7853982f; EnterCriticalSection(&cs); if(nv==24){ memmove(V,V+1,sizeof(voice_t)*23); nv=23; }
    V[nv++]=(voice_t){s,0,rate,vol*1.4142f*cosf(a),vol*1.4142f*sinf(a)}; LeaveCriticalSection(&cs); return 0; }
API void mb_music(int s, float vol){ EnterCriticalSection(&cs); if(s>=0 && s<ns && s!=mus){ mus=s; mpos=0; } mvol=vol; LeaveCriticalSection(&cs); }
API int mb_voices(void){ return nv; }
API void mb_close(void){ if(dev){ running=0; SetEvent(ev); WaitForSingleObject(th,500); CloseHandle(th); waveOutReset(dev); for(int i=0;i<NB;i++) waveOutUnprepareHeader(dev,&H[i],sizeof H[i]); waveOutClose(dev); CloseHandle(ev); dev=0; } for(int i=0;i<ns;i++) free(S[i].d); ns=nv=0; mus=-1; }
