/** GAME-003 mirror of FDominoInitial13PointRule. Match lifetime, never reset per set. */
export type Initial13 = { active: boolean; committed: boolean; phantomTeam: number | null; points: number; hands: number; officialAward: number; wasInitial: boolean; reason: string };
export const newInitial13 = (): Initial13 => ({ active:true, committed:false, phantomTeam:null, points:0, hands:0, officialAward:0, wasInitial:true, reason:"new_match" });
export function initial13Award(state:Initial13,winner:number|null,award:number,scores:readonly number[]):Initial13 {
  const n={...state};
  if(scores.some(s=>s>0)){n.active=false;n.committed=true;n.phantomTeam=null;n.points=0;n.hands=0;}
  n.wasInitial=n.active;n.officialAward=0;
  if(winner===null||award===0){n.reason="non_scoring";return n;}
  if(!Number.isSafeInteger(award)||award<0)throw Error("invalid_award");
  if(!n.active){n.officialAward=award;n.committed=true;n.reason="normal";return n;}
  const interrupted=n.phantomTeam!==null&&n.phantomTeam!==winner;
  if(interrupted){n.points=0;n.hands=0;}
  n.phantomTeam=winner;
  const combined=n.points+award;if(combined>2147483647)throw Error("integer_overflow");
  if(award>=13){n.officialAward=combined;n.active=false;n.committed=true;n.phantomTeam=null;n.points=0;n.hands=0;n.reason="first_official";}
  else{n.points=combined;n.hands++;n.reason=interrupted?"interrupted":"phantom_added";
    if(n.hands===3){n.phantomTeam=null;n.points=0;n.hands=0;n.reason="phantom_expired";}}
  return n;
}
