#pragma once
#include <lorrs/formats.hpp>
#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <sstream>
namespace contracts {
using Test=std::function<void()>;
inline auto& cases(){static std::map<std::string,Test> result;return result;}
struct Register {Register(std::string name,Test test){if(!cases().emplace(std::move(name),std::move(test)).second)throw std::logic_error("duplicate test name");}};
template<template<class> class T> struct RegisterFormats {
 explicit RegisterFormats(std::string name){using namespace lorrs::serialization;Register(name+".text",&T<Text>::run);Register(name+".binary",&T<Binary>::run);Register(name+".wire",&T<Wire>::run);}
};
inline int run(int argc,char** argv){
 if(argc!=2){std::cerr<<"Expected exactly one contract test name\n";return 2;}
 auto it=cases().find(argv[1]);if(it==cases().end()){std::cerr<<"Unknown test: "<<argv[1]<<'\n';return 2;}
 try{it->second();return 0;}catch(const std::exception& e){std::cerr<<it->first<<": "<<e.what()<<'\n';return 1;}
}
template<class E,class Fn> void rejects(Fn&& fn){try{fn();}catch(const E&){return;}throw std::runtime_error("expected exception was not thrown");}
}
#define CHECK(...) do{if(!(__VA_ARGS__))throw std::runtime_error(std::string(__FILE__)+":"+std::to_string(__LINE__)+": " #__VA_ARGS__);}while(false)
#define REJECTS_AS(E,...) ::contracts::rejects<E>([&]{(void)(__VA_ARGS__);})
#define REJECTS(...) REJECTS_AS(std::exception,__VA_ARGS__)
#define CASE(name) static void name(); static const ::contracts::Register reg_##name(#name,&name); static void name()
#define FORMAT_CASE(name) template<class F> struct name {static void run();}; static const ::contracts::RegisterFormats<name> reg_##name(#name); template<class F> void name<F>::run()
