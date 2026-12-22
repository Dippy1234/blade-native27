// Lists the microphones macOS has, their volume and range, and which is chosen. Reads settings only, never records.
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>
#include <stdlib.h>
static UInt32 get(AudioObjectID o,UInt32 sel,UInt32 scope,UInt32 el,void*v,UInt32 n){
	AudioObjectPropertyAddress a={sel,scope,el};return AudioObjectHasProperty(o,&a)&&!AudioObjectGetPropertyData(o,&a,0,0,&n,v);}
int main(void){
	AudioObjectID d[64],chosen=0;AudioObjectPropertyAddress a={'dev#','glob',0};UInt32 n=sizeof d;
	if(AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,0,0,&n,d))return 1;
	get(kAudioObjectSystemObject,'dIn ','glob',0,&chosen,4);
	for(UInt32 i=0;i<n/4;i++){
		AudioObjectPropertyAddress s={'stm#','inpt',0};UInt32 z=0;
		if(AudioObjectGetPropertyDataSize(d[i],&s,0,0,&z)||!z)continue;
		CFStringRef name=0;char t[128]="?";get(d[i],'lnam','glob',0,&name,sizeof name);if(name)CFStringGetCString(name,t,sizeof t,kCFStringEncodingUTF8);
		printf("%s%s\n",t,d[i]==chosen?"   <- chosen":"");
		UInt32 busy=0;get(d[i],'gone','glob',0,&busy,4);printf("   in use: %u\n",busy);
		for(UInt32 e=0;e<3;e++){Float32 v,db;AudioValueRange r={0,0};
			if(!get(d[i],'volm','inpt',e,&v,4))continue;
			get(d[i],'vold','inpt',e,&db,4);get(d[i],'vdb#','inpt',e,&r,sizeof r);
			printf("   volume[%u]: %.0f%%  %.1f dB (%.1f to %.1f)\n",e,v*100,db,r.mMinimum,r.mMaximum);}
	}
}
