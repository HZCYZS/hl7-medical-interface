rm -rf ./Debug
mkdir Debug
arm-linux-gnueabihf-g++ -ggdb -ffunction-sections -O0   -fPIC -c hl7_api.cpp -o Debug/hl7_api.o -MD -MF Debug/hl7_api.dep
arm-linux-gnueabihf-g++ -ggdb -ffunction-sections -O0   -fPIC -c log_to_fd.cpp -o Debug/log_to_fd.o -MD -MF Debug/log_to_fd.dep

arm-linux-gnueabihf-g++ -shared -o Debug/hl7_api.so -Wl,-gc-sections    -Wl,--start-group Debug/hl7_api.o Debug/log_to_fd.o -Wl,--rpath='$ORIGIN'  -Wl,-soname,hl7_api.so  -Wl,--end-group
