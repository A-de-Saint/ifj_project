# HOW TO ADD A TEST
-------------------------

## Writing the test
- create a `.cpp` file inside unit\_tests/ and name it `[module_name]_test.cpp`
- include the module's header and `<gtest/gtest.h>`
- make sure the module's header has `extern "C" {` and `}` inside `#ifdef __cplusplus`
```
// inside .h file
// ifndef MODULE_H define MODULE_H ...

#ifdef __cplusplus
    extern "C" {
#endif

// includes, macros, declarations...

#ifdef __cplusplus
    }
#endif

//...
```
- write the test itself

## Compilation
- in this directory (that is tests/build/), run `cmake ..`
- afterward, compile using `make [module_name]_test`
- then, run `./[module_name]_test` and see the results
- to compile all available tests, simply compile using `make`

## CTest
> this option assumes that you have ctest installed
- alternatively, after compilation, you can use `ctest [module_name]_test`
- to run all available compiled tests, use just `ctest`
