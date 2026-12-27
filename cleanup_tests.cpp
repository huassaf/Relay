// This test executable runs in a separate build/Relay-cleanup-test folder.
#include "updates.h"
#include <cstdio>
using namespace relay;
using namespace relay::updates;
#define TEST(expr) do{if(!(expr)){printf("TEST_FAIL_%d\n",__LINE__);fflush(stdout);return 1;}}while(0)
int main(){
    TEST(!_wcsicmp(filename(folderOf(self())).c_str(),L"Relay-cleanup-test"));
    TEST(!_wcsicmp(filename(self()).c_str(),L"Relay.exe"));
    const Bytes old={1,2,3,4,5},other={11,12,13};
    const W hash=fingerprint(old),otherHash=fingerprint(other),path=backup(hash);
    Cleanup first,next;
    TEST(validHash(hash)&&!fileExists(first.receipt()));
    TEST(writeNew(path,old));
    // Simulate quitting while another process still holds the backup.
    Handle lock(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
    TEST(lock);
    first.begin(hash);
    TEST(first.active()&&fileExists(path)&&fileExists(first.receipt()));
    TEST(!first.attempt());
    lock.reset();
    next.begin(L"");
    TEST(!next.active()&&!fileExists(path)&&!fileExists(first.receipt()));
    // A different file at the expected name must survive.
    TEST(writeNew(path,other));first.begin(hash);
    TEST(first.active()&&fileExists(path)&&fileExists(first.receipt()));
    TEST(removeExact(path,otherHash));
    TEST(first.attempt()&&!fileExists(first.receipt()));
    // A foreign receipt and unrelated adjacent file must stay unchanged.
    TEST(writeNew(first.receipt(),other)&&writeNew(path,old));
    next.begin(L"");
    TEST(!next.active()&&fileExists(path)&&fileExists(next.receipt()));
    TEST(removeExact(next.receipt(),otherHash));
    first.begin(hash);
    TEST(!first.active()&&!fileExists(path)&&!fileExists(first.receipt()));
    TEST(packageName(L"Relay (1).relayupdate")&&!packageName(L"Relay-Docs.relayupdate"));
    puts("TEST_PASSED");fflush(stdout);return 0;
}
