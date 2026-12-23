#include "whole_number.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
int main(void){const double v[]={0,1,2,100,400,512,0.99,1.5,511.999,-1,-2.7,4294967296.0,1e15,9007199254740993.0,4e18,-4e18,1e30,-1e30,1e-300};
	int bad=0;for(unsigned i=0;i<sizeof(v)/sizeof(v[0]);i++){uint64_t b;memcpy(&b,&v[i],8);const int64_t is=blade_whole_number(b),want=v[i]>9e18?INT64_MAX:v[i]<-9e18?INT64_MIN:(int64_t)v[i];if(is!=want){printf("%g: %lld\n",v[i],(long long)is);bad++;}}
	const double odd[]={INFINITY,-INFINITY};uint64_t b;memcpy(&b,&odd[0],8);bad+=blade_whole_number(b)!=INT64_MAX;memcpy(&b,&odd[1],8);bad+=blade_whole_number(b)!=INT64_MIN;puts(bad?"WRONG":"right");return bad;}
