// Use the actual WEB transport, including its preservation of unknown fields.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';
import { spawnSync } from 'node:child_process';
const [, , web, host] = process.argv;
const moduleAt = name => import(pathToFileURL(web+'/public/'+name+'.js'));
const { specs, factory } = await moduleAt('patches');
const { encodeAif, decodeAif, exportField, importField, webPatch, importWeb } = await moduleAt('field');
const read = file => JSON.parse(readFileSync(new URL('../analogbeast_field/'+file,import.meta.url)));
const engine = read('recipe.json').card.asks[0];
assert.equal(engine.more.length,30);
const live = values => values.slice(8,21).concat(values.slice(22,39));
const metadata = [...engine.params,...engine.more];
for(let i=0;i<38;i++){
    const spec = specs[i+(i>=21)];
    assert.deepEqual([metadata[i].low, metadata[i].high],[spec.min,spec.max]);
}
assert.deepEqual(engine.more.map(v=>v.start),live(factory[0].values));
const wobble = read('../tests/ab14_wobble_test.json');
assert.deepEqual(live(importField(wobble).values),wobble.op1f_more.engine.values);
let cases = [wobble,...engine.sounds.map(s=>read(s.file)),read('korg-init.json'),read('init-saw.json')];
for(let count=14;count<=31;count++){
    const extra=specs.slice(8,8+count).map(v=>v.max);
    extra[13]=1;
    cases.push({...cases[0],abfield_extra:extra});
}
let seed=140;
for(let n=0;n<1002;n++){
    const values=specs.map(({min,max})=>{
        seed=(Math.imul(seed,1664525)+1013904223)>>>0;
        return n===0?min:n===1?max:min+seed%(max-min+1);
    });
    cases.push(exportField({name:'stress',values}));
}
function roundTrip(docs){
    const input=docs.map(d=>JSON.stringify(d.abfield_extra)??'').join('\n')+'\n';
    const result=spawnSync(host,['bridge'],{input,encoding:'utf8'});
    assert.equal(result.status,0,result.stderr);
    const lines=result.stdout.trim().split('\n');
    assert.equal(lines.length,docs.length);
    return docs.map((doc,i)=>{
        const [json,...words]=lines[i].split(' ');
        const values=words.map(Number);
        const original=importField(doc);
        assert.deepEqual(values,live(original.values));
        const op1f_more={engine:{name:'analogbeast',values}};
        const saved={...doc,op1f_more,abfield_extra:JSON.parse(json)};
        const fromField=decodeAif(encodeAif(saved));
        const backup=importWeb(webPatch(fromField));
        assert.deepEqual(backup.values,original.values);
        // WEB copies the old op1f_more. Edit one extension, one native
        // knob and all five host values, then send the result back.
        backup.values[13]=(backup.values[13]+1)%10;
        backup.values[7]=backup.values[7]===0?1:-backup.values[7];
        backup.values.splice(39,5,111,2000,31000,10000,23909);
        const edited=decodeAif(encodeAif(exportField(backup)));
        assert.deepEqual(edited.values,backup.values);
        assert.deepEqual(edited.field.op1f_more,op1f_more);
        return edited.field;
    });
}
roundTrip(roundTrip(cases));
console.log(cases.length,'FIELD/WEB cases twice, 43 settings, AIFF-C and WEB v1');
