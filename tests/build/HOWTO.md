# HOW TO ADD A TEST
-------------------------

## Writing the test
- create a `.cpp` file inside unit\_tests/ and name it `[module_name]_test.cpp`
- include the module's header and `<gtest/gtest.h>`
- make sure the module's header has `extern "C" {` and `}` inside `#ifdef __cplusplus`
- write the test itself