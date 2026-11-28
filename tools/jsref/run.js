// headless run of the JavaScript game: parity hashes and speed
const {load,CellStates,restrictTypes,gridHash,organismHash}=require('./common');

const HELP=`usage: node run.js [options]
  --seed N          simulation seed (1)
  --cols N          grid columns (200)
  --rows N          grid rows (200)
  --ticks N         ticks to run (1000)
  --every N         print hashes every N ticks (100)
  --no-mutation     global mutability 0
  --types a,b,c     only these living cell types
  --set name=value  change a hyperparameter (value is read as JSON), repeatable
  --random-orgs N   start with N random creatures instead of the usual one
  --zones N         random fertility (noise seed N) and mutation (seed N+1) maps
  --walls N         random walls from noise seed N
  --octaves N       noise detail layers for --zones and --walls (1)
  --load file       start from a world save
  --save file       save the world at the end
  --stats           print the recorded history at the end
  --bench           print only the speed`;

const options={seed:1,cols:200,rows:200,ticks:1000,every:100,set:[]};
const args=process.argv.slice(2);
const fail=message=>{console.error(message+'\n'+HELP);process.exit(2);};
const value=()=>args.length?args.shift():fail('missing value');
const integer=(min)=>{
    const n=Number(value());
    if(!Number.isInteger(n)||n<min)
        fail('expected a whole number of at least '+min);
    return n;
};
while(args.length){
    const arg=args.shift();
    if(arg==='--seed')options.seed=integer(0);
    else if(arg==='--cols')options.cols=integer(1);
    else if(arg==='--rows')options.rows=integer(1);
    else if(arg==='--ticks')options.ticks=integer(0);
    else if(arg==='--every')options.every=integer(1);
    else if(arg==='--no-mutation')options.set.push('useGlobalMutability=true','globalMutability=0');
    else if(arg==='--types')options.types=value().split(',');
    else if(arg==='--set')options.set.push(value());
    else if(arg==='--random-orgs')options.random_orgs=integer(0);
    else if(arg==='--zones')options.zones=integer(0);
    else if(arg==='--walls')options.walls=integer(0);
    else if(arg==='--octaves')options.octaves=integer(1);
    else if(arg==='--load')options.load=value();
    else if(arg==='--save')options.save=value();
    else if(arg==='--stats')options.stats=true;
    else if(arg==='--bench')options.bench=true;
    else fail('unknown option '+arg);
}

if(options.types){
    for(const name of options.types){
        if(!CellStates.living.some(state=>state.name===name))
            fail('unknown cell type '+name);
    }
    restrictTypes(options.types);
}

const fs=require('fs');
const Hyperparams=load('Hyperparameters');
function applySettings(){
    for(const pair of options.set){
        const [key,...rest]=pair.split('=');
        if(!(key in Hyperparams)||rest.length===0)
            fail('bad setting '+pair);
        Hyperparams[key]=JSON.parse(rest.join('='));
    }
}
applySettings();

const Random=load('Utils/Random');
const WorldEnvironment=load('Environments/WorldEnvironment');
const FossilRecord=load('Stats/FossilRecord');

let draws=0;
//counts the simulation's random numbers. setting a seed replaces the stream, so wrap it again
let counted;
function countDraws(){
    if(Random.next===counted)
        return;
    draws=0;
    const stream=Random.next;
    counted=Random.next=()=>{draws++;return stream();};
}
Random.setSeed(options.seed);
countDraws();

//cell size 1, so the stub renderer's size gives the grid size
const env=new WorldEnvironment(1);
env.resizeGridColRow(1,options.cols,options.rows);
const Organism=load('Organism/Organism');
const Generator=load('Organism/RandomOrganismGenerator');
//the same steps as World::spawnRandom
function spawnRandom(count){
    for(let n=0;n<count;n++){
        const prototype=Generator.generate(env);
        const col=Math.floor(8+Math.random()*(env.grid_map.cols-16));
        const row=Math.floor(8+Math.random()*(env.grid_map.rows-16));
        const org=new Organism(col,row,env,prototype);
        if(org.isClear(col,row)){
            env.addOrganism(org);
            FossilRecord.addSpecies(org,null);
        }
    }
}
if(options.load){
    //loading asks the page whether the file's controls should apply
    global.$=()=>({is:()=>true});
    //species names made while loading come from the page's generator, not the simulation
    env.loadRaw(JSON.parse(fs.readFileSync(options.load,'utf8')));
    countDraws();
    applySettings();
}
const ZoneMaps=load('Grid/ZoneMaps');
const WorldConfig=load('WorldConfig');
const noise=(name,seed)=>Object.assign(WorldConfig.noise[name],{seed,octaves:options.octaves||1});
if(options.zones!==undefined){
    noise('fertility',options.zones);
    noise('mutation',(options.zones+1)>>>0);
    ZoneMaps.randomize(env.grid_map,'fertility');
    ZoneMaps.randomize(env.grid_map,'mutation');
}
if(options.walls!==undefined){
    //the same steps as EnvironmentController.randomizeWalls
    const settings=noise('walls',options.walls);
    env.clearWalls();
    ZoneMaps.forEachNoise(env.grid_map,settings,(cell,value)=>{
        if(value>settings.threshold&&value<settings.threshold+settings.thickness){
            if(cell.owner!=null)
                cell.owner.die();
            env.changeCell(cell.col,cell.row,CellStates.wall,null);
        }
    });
}
if(!options.load)
    Random.run(()=>options.random_orgs?spawnRandom(options.random_orgs):env.OriginOfLife());

const report=()=>console.log(
    `tick ${env.total_ticks} orgs ${env.organisms.length} grid ${gridHash(env.grid_map)} life ${organismHash(env)} `+
    `species ${Object.keys(FossilRecord.extant_species).length} draws ${draws}`);

if(!options.bench)
    report();
let organism_ticks=0;
const start=process.hrtime.bigint();
for(let n=1;n<=options.ticks;n++){
    env.update();
    organism_ticks+=env.organisms.length;
    //an automatic reset after extinction sets total_ticks back to 0, so count with n
    if(!options.bench&&n%options.every===0)
        report();
}
const seconds=Number(process.hrtime.bigint()-start)/1e9;
if(options.bench){
    console.log(`${options.cols}x${options.rows} seed ${options.seed} ticks ${options.ticks}: `+
        `${seconds.toFixed(2)} s, ${(options.ticks/seconds).toFixed(0)} ticks/s, `+
        `${(organism_ticks/seconds/1e6).toFixed(2)} M organism-updates/s, `+
        `${env.organisms.length} organisms at end, ${env.reset_count} resets`);
}
if(options.stats){
    const view=new DataView(new ArrayBuffer(8));
    const bits=value=>{
        view.setFloat64(0,value);
        return view.getBigUint64(0).toString(16).padStart(16,'0');
    };
    FossilRecord.tick_record.forEach((tick,i)=>{
        const counts=FossilRecord.av_cell_counts[i];
        console.log(['stat',tick,FossilRecord.pop_counts[i],FossilRecord.species_counts[i],
            bits(FossilRecord.av_mut_rates[i]),bits(FossilRecord.av_cells[i]),
            ...CellStates.living.map(state=>bits(counts[state.name]||0))].join(' '));
    });
}
if(options.save)
    fs.writeFileSync(options.save,JSON.stringify(env.serialize()));
