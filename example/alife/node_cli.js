'use strict';
const vm = require('node:vm');
const addon = require(require('node:path').resolve(process.argv[2]));
function newRealm() {
    const realm = vm.createContext(Object.create(null));
    return [realm, source => vm.runInContext(source, realm)];
}
process.exitCode = addon.run(newRealm, process.argv.slice(3));
