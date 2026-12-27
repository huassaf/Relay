#include "updates.h"
#include <cstdio>
using namespace relay;
int main(){
    Bytes b;
    if(!updates::load(L"updates\\Relay.relayupdate",b)||updates::verify(b)!=releaseNumber){
        std::puts("TEST_FAIL_SIGNATURE");return 1;
    }
    for(size_t offset:{size_t(8),size_t(25000),b.size()-1}){
        b[offset]^=1;
        if(updates::verify(b)!=0){std::puts("TEST_FAIL_MUTATION");return 2;}
        b[offset]^=1;
    }
    b.pop_back();if(updates::verify(b)!=0){std::puts("TEST_FAIL_LENGTH");return 3;}
    std::puts("TEST_PASSED");return 0;
}
