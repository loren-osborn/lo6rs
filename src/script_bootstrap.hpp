#pragma once
#include <string_view>
namespace lo6rs::scripting::detail {
inline constexpr std::string_view BOOTSTRAP = R"JS(
(function(global, describe, get, set, invoke, generic, bitfield, hostCall) {
    'use strict';
    var objects=[], lists=[];
    function checked(r) { if (r[0]==='error') throw new Error(r[1]); return r; }
    function wrap(id) {
        if (objects[id]) return objects[id];
        var d=checked(describe(id))[1], o=Object.create(null);
        d[0].forEach(function(n) {
            // Recovered keys may coincide with a declared method. Preserve
            // method dispatch; lo6rsProperties gives explicit typed access.
            if(d[1].indexOf(n)>=0)return;
            Object.defineProperty(o,n,{enumerable:true,
                get:function(){return unpack(get(id,n));},
                set:function(v){var p=pack(v);checked(set(id,n,p[0],p[1]));}});
        });
        d[1].forEach(function(n) {
            Object.defineProperty(o,n,{enumerable:true,value:function(){
                var a=[id,n]; for(var i=0;i<arguments.length;i++){var p=pack(arguments[i]);a.push(p[0],p[1]);}
                return unpack(invoke.apply(null,a));
            }});
        });
        objects[id]=o;return Object.preventExtensions(o);
    }
    function list(id) { if(!lists[id]) lists[id]=Object.freeze(Object.create(null));return lists[id]; }
    function pack(v,depth) {
        depth=depth||0;if(depth>=64)throw new TypeError("array nesting limit");
        if(v===null||v===undefined)return ['null',null];
        var t=typeof v;if(t==='number'||t==='boolean'||t==='string')return [t,v];
        var i=objects.indexOf(v);if(i>=0)return ['object',i];
        i=lists.indexOf(v);if(i>=0)return ['list',i];
        if(Array.isArray(v)){if(v.length>65536)throw new RangeError('array length limit');var a=[];for(var j=0;j<v.length;j++)a.push(pack(v[j],depth+1));return ['array',a];}
        throw new TypeError('not a reflected value');
    }
    function unpack(r) { checked(r);if(r[0]==='object')return wrap(r[1]);if(r[0]==='list')return list(r[1]);if(r[0]==='array')return r[1].map(unpack);return r[1]; }
    function objectId(o) { var i=objects.indexOf(o); if(i<0) throw new TypeError('expected reflected object'); return i; }
    global.lo6rsProperties=Object.freeze({
        get:function(o,k){return unpack(get(objectId(o),k));},
        set:function(o,k,v){var p=pack(v);return unpack(set(objectId(o),k,p[0],p[1]));}
    });
    global.lo6rsGeneric=Object.freeze({
        keys:function(o){return unpack(generic('keys',objectId(o)));},
        get:function(o,k){return unpack(generic('get',objectId(o),k));},
        set:function(o,k,v){return unpack(generic('set',objectId(o),k,v));},
        add:function(o,k,v){return unpack(generic('add',objectId(o),k,v));},
        erase:function(o,k){return unpack(generic('erase',objectId(o),k));}
    });
    global.lo6rsBitfield=Object.freeze({
        get:function(o,p,f){return unpack(bitfield('get',objectId(o),p,f));},
        set:function(o,p,f,v){var a=pack(v);return unpack(bitfield('set',objectId(o),p,f,a[0],a[1]));}
    });
    global.lo6rsHost=Object.freeze({call:function(name){
        var args=pack(Array.prototype.slice.call(arguments,1));
        return unpack(hostCall(name,args[0],args[1]));
    }});
    // Keep retained functions private to this bootstrap closure, independently
    // of later global rebinding. Trusted scripts are not a security boundary.
    var retained=Object.create(null);
    Object.defineProperty(global,'__lo6rs_capture',{value:function(name,id){
        var fn=global[name];if(typeof fn!=='function')throw new TypeError('not a callable global');
        retained[id]=fn;
    }});
    Object.defineProperty(global,'__lo6rs_release',{value:function(id){delete retained[id];}});
    Object.defineProperty(global,'__lo6rs_clear_retained',{value:function(){retained=Object.create(null);}});
    Object.defineProperty(global,'__lo6rs_call_retained',{value:function(id,args){
        var fn=retained[id];if(typeof fn!=='function')throw new TypeError('invalid retained callable');
        return pack(fn.apply(undefined,unpack(args)));
    }});
    global.__lo6rs_has_callable=function(name){return typeof global[name]==='function';};
    global.__lo6rs_wrap=wrap;global.__lo6rs_list=list;
    global.__lo6rs_call=function(name,args){
        var fn=global[name];if(typeof fn!=='function')throw new TypeError('not a callable global');
        return pack(fn.apply(undefined,unpack(args)));
    };
})(this,__lo6rs_describe,__lo6rs_get,__lo6rs_set,__lo6rs_invoke,__lo6rs_generic,__lo6rs_bitfield,__lo6rs_host_call);
)JS";
} // namespace lo6rs::scripting::detail
