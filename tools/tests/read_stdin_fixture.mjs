// Non-secret UTF-8 pipe fixture used by verify_master92_stdin_compat.ps1.
const chunks=[];
process.stdin.on('data',chunk=>chunks.push(Buffer.from(chunk)));
process.stdin.on('end',()=>{
  try {
    const bytes=Buffer.concat(chunks);
    let parsed;
    try { parsed=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(bytes)); }
    finally { bytes.fill(0); for(const chunk of chunks)chunk.fill(0); }
    const expected='Azeri: şəfəq / emoji: 🎲';
    if(parsed.fixture!==expected||parsed.count!==4){
      throw Error('fixture_mismatch');
    }
    process.stdout.write('stdin_fixture_PASS\n');
  } catch {
    process.stdout.write('stdin_fixture_FAIL\n');
    process.exitCode=2;
  }
});
