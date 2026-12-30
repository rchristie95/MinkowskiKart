// What Rob says. Statements about physics come from the papers or the notes in their rooms.
// A question is {q, a, then}: q is the visitor's line, a is Rob's answer in one or more parts, then is the branch it opens.
//   pose:true   Rob ends with a question of his own, so the visitor has to pick one of the replies in "then"
//   tech:true   only offered to visitors who said they know some physics
//   met:"id"    only offered once that paper has come up
//   to:"id"     the conversation moves on to that paper afterwards
//   go:["id"]   rooms to offer after the answer
const x=id=>"https://arxiv.org/abs/"+id;
export const HELLO={a:["Hi. I'm Rob. We can talk about any of the papers. How much physics have you done? I'll pitch it differently."],
 replies:[{q:"None. Keep it simple.",tech:false,a:"That's fine. I'll leave the equations out, and you can stop me at any point. Where would you like to start?"},
  {q:"Enough to follow an equation.",tech:true,a:"Good. I'll add some of the technical questions, and you can go into the derivations if you want to. Where would you like to start?"}]};
export const AGAIN="What else would you like to know?";
export const WHICH="Which one?";
export const LAST=n=>`We got as far as ${n}. We can carry on from there, or talk about something else.`;
export const BYE="Good to talk to you. The doors are open.";
export const PITCH={up:"Fine. I'll add the technical questions.",down:"Fine. I'll leave the technical questions out."};

export const GENERAL=[
 {q:"What do you work on?",a:["Open quantum systems, mostly. A textbook problem usually starts with a system that is perfectly isolated. Real ones aren't. Heat, light or other fields are always touching them.",
   "That contact does two different things. It pushes the system about at random, and it washes out the quantum links between one possibility and another. Most of my papers are about telling those two effects apart."],then:[
  {q:"What do you mean by quantum links?",a:["Take a particle that could be on the left or on the right. It can also be in a combination of the two, and then the two parts can interfere, like waves. What ties them together is called coherence.",
    "When the surroundings pick up information about which side the particle is on, that tie fades. We call it decoherence."],then:[
   {q:"So does the particle pick a side?",a:["Each time you look, you find it on one side. Decoherence explains why you no longer see interference between the two. It doesn't explain why you got left and not right.",
     "That second question is still argued about. The calculations in these papers give the same answers whichever way you lean."]},
   {q:"How would I see that it had gone?",a:["You look for something that only exists while the tie is there. In a double well, that's the fine ripple between the two humps of the Wigner function. As the tie fades, the ripple goes first and the two humps stay.",
     "In the sound paper you can hear it instead. Your two ears stop disagreeing."]},
   {q:"How quickly does it fade?",a:["It depends entirely on what is touching what. For the pair of proteins, it takes less than a tenth of a picosecond. For the field in Cosmic Lockdown, you count in units of the expansion of space instead."]}]},
  {q:"And the random pushes?",a:["Think of a grain of pollen in water. It jitters because molecules keep hitting it, and it slows down because it has to push through them. The kicks and the drag come from the same water, so you can't change one and leave the other alone.",
    "The same bookkeeping holds for a quantum system. When a model gets it wrong, the system settles at the wrong temperature, or the probabilities stop making sense."],then:[
   {q:"Stop making sense how?",a:["They go negative. The best-known equation for a quantum particle in a heat bath does that if you push it to low temperature. You can repair it with one extra term, and that repair causes trouble of its own near absolute zero."],then:[
    {q:"What kind of trouble?",a:["The extra term grows without limit as the temperature drops. That's one of the things the tunnelling paper deals with, so we could go there."],to:"tunnelling"},
    {q:"Which equation is that?",tech:true,a:["The Caldeira-Leggett master equation. It doesn't preserve positivity at low temperature. Adding a double commutator in momentum, with a coefficient that goes as one over T, puts it into Lindblad form."]}]}]},
  {q:"Which equation do you use?",tech:true,a:["Usually a Lindblad equation for the density matrix, together with a stochastic Schrödinger equation for single runs. The first is an ensemble description. The second gives a pure state conditioned on one noise history, and its average gives the first one back.",
    "I use both because they answer different questions. The ensemble tells you the odds. A single run tells you how the change happens."]}]},
 {q:"Proteins, inflation, IBM chips. What's the connection?",a:["The structure of the problem. You keep a small part, you give up on following everything around it, and you ask what the small part does on its own. Giving up on the rest is what makes the answer random.",
   "What changes from paper to paper is what you keep and what you give up."],then:[
  {q:"What do you give up in each one?",a:["With the proteins, it's the motion of the protein and the water. In the tunnelling papers, it's a heat bath. In Cosmic Lockdown, it's other fields that fill the same space.",
    "Inflation is the odd one. There, what you give up is a leftover part of the same field."],then:[
   {q:"Why is that odd?",a:["Because nobody put it there. In the others, you choose the surroundings and how strongly they couple. In inflation, the expansion of space produces them, and their strength follows from the calculation."],to:"inflation"},
   {q:"Can you choose badly?",a:["Yes. If you give up on something that keeps a memory of what you did to it, the simple equations fail, because what happens next then depends on the past. Cosmic Lockdown has an appendix that looks at a case like that."]}]},
  {q:"Isn't that just one trick used eight times?",a:["The mathematics carries over. The conclusions don't. In Cosmic Lockdown, contact with the surroundings stops a transition. In the rare-paths paper, the same kind of contact speeds one up.",
    "If the trick gave the same answer every time, there wouldn't be much to write about."],then:[
   {q:"How can it do both?",a:["It depends on what the surroundings measure, how strongly, and what the system would have done without them. We can look at it from either side. Which do you want?"],pose:true,then:[
    {q:"The one where it stops.",a:["Then we should talk about a field that can't leave its valley."],to:"lockdown"},
    {q:"The one where it speeds up.",a:["Then we should talk about a particle that crosses more often than it ought to."],to:"paths"}]}]}]},
 {q:"Which room should I see first?",a:["That depends on what you want out of it."],pose:true,then:[
  {q:"Something to play with.",a:["The tunnelling race, or the protein pair. In the first you turn up the heat and see who gets across. In the second you pull two proteins apart and watch the link between them weaken."],go:["tunnelling","dimers"]},
  {q:"Something I haven't seen before.",a:["The Sound of Decoherence, with headphones. You walk around inside a table of numbers and hear it lose its quantum part."],go:["sound"]},
  {q:"The big questions.",a:["Cosmic Lockdown asks whether a universe can get stuck in the wrong state. The inflation room is about where the randomness in the early universe comes from. I'd start with the first, because it needs less background."],go:["lockdown","inflation"]},
  {q:"Something with real data.",a:["The quantum circuit. The amber points on the wall came from an IBM machine, and half of them look terrible. That's in the paper too."],go:["circuit"]}]},
 {q:"How much of this lab is real?",a:["There are three kinds of thing in here. Most of what moves is the equations from the papers, solved in your browser while you walk around. Some of it is replayed: the protein snapshots and the runs on the IBM machine.",
   "The third kind is drawing. The bars in Cosmic Lockdown and the threads between the proteins are there to help you see something. The notes in each room tell you which is which."],then:[
  {q:"Would the numbers in here match the papers?",a:["The equations and the settings do. The number of runs doesn't. A paper averages over far more of them than your browser can do while you wait, so what you see here scatters more."]},
  {q:"What did you have to simplify?",a:["In the rare-paths room, the rule for keeping a new path leaves out one factor from the paper. That's fine for watching how the method works, and it isn't good enough for quoting a rate. The note on the wall says so.",
    "The sound room plays ten energy levels, not twelve, and starts higher, because phone speakers can't reach the lowest notes."]}]}];

export const PAPERS=[
 {id:"inflation",short:"inflation",url:x("2606.12636"),q:"Quantum Stochastic Inflation",a:["During inflation, space stretches so fast that small ripples in a field end up longer than the region we want to describe. Each one that crosses that size joins the average field in the region, and gives it a small random push.",
   "The usual way to handle this is to treat the pushes as ordinary noise, so the field takes a random walk. That idea goes back to Starobinsky in the 1980s. We wanted to know where the ordinary noise comes from, if everything starts out quantum."],more:[
  {q:"So where does it come from?",a:["From redefining what you mean by the region. Its size is fixed, but space keeps stretching, so new ripples keep joining. Each time that happens you have to work out the average again.",
    "The new average doesn't use everything. A piece is left over, and it's entangled with what you kept. You drop that piece, and dropping it is the step that turns a quantum evolution into a random one."],then:[
   {q:"Why not keep the leftover piece?",a:["You could, and then nothing would be random. But you'd have to keep every piece from every moment, and none of them comes back to affect the region again. For a question about the region itself, they're no use to you."]},
   {q:"Does anyone measure it?",a:["Nobody has to. You can still ask what would happen if someone did, and the answer is useful. Each way of measuring the leftover piece gives a different random story for the region, and they all average to the same thing.",
     "One of those ways gives back the random walk that people have used all along."],then:[
    {q:"Which one?",tech:true,a:["Homodyne detection of the decoupled mode, adapted to the field. In the massless, super-Hubble, overdamped limit, the expectation value of the field then follows the Starobinsky Langevin equation with one real noise."]},
    {q:"That sounds like quantum jumps or noise.",met:"jumps",a:["It's the same idea. In that paper we compared the two kinds of story for a particle in a bowl. Here the bowl is a patch of the universe, and the detector is imaginary."]}]},
   {q:"Where exactly does it stop being unitary?",tech:true,a:["Only at the trace. The incoming modes evolve unitarily, and the redefinition is a unitary that entangles the new bulk with a decoupled mode. Then we trace over that mode, and to first order in the time step what remains is a GKLS equation with one Lindblad operator."]}]},
  {q:"What did you find that people didn't know?",a:["That the random pushes and the friction are one effect. People normally write down the friction from the expansion, then add the noise. In our derivation they arrive together, through a single channel.",
    "It also tells you when the random walk is the right picture, and that depends on how heavy the field is. What would you guess: which kind behaves more classically?"],pose:true,then:[
   {q:"The heavy one, like a heavy object.",a:["It's the other way round. The light field ends up as a very broad mixture, and you can treat that as ordinary chance. The heavy field stays close to a single quantum state.",
     "A heavy field takes in very little of the noise. It swings about its resting point and settles, and there isn't enough randomness to call it a random walk."],then:[
    {q:"What counts as heavy?",a:["You compare its mass with the expansion rate. The line is at one and a half times the Hubble rate. Below that, the field creeps. Above it, the field swings back and forth as it settles."]},
    {q:"How do you tell a mixture from a pure state?",a:["There's a number for it, called purity. It's one for a single quantum state and falls towards zero for a broad mixture. Right on the line between light and heavy, we get 0.978, which is still very close to pure."]}]},
   {q:"The light one.",a:["Yes. The light field takes in the noise and spreads out, and its state becomes a very broad mixture. At that point ordinary chance describes it well.",
     "A heavy field stays close to a single quantum state. It swings and settles, like a pendulum with some drag."],then:[
    {q:"What counts as light?",a:["You compare its mass with the expansion rate. The line is at one and a half times the Hubble rate. Below that, the field creeps. Above it, the field swings back and forth as it settles."]},
    {q:"Is the old method wrong for heavy fields, then?",a:["For heavy fields, yes, if you mean a random walk in the field alone. The full equation, which keeps track of the momentum as well, still holds. What fails is the step where you throw the momentum away."]}]}]},
  {q:"Why does the momentum matter?",tech:true,a:["If you average the field over a region, its partner isn't the averaged momentum density. It's the total momentum in that region. The difference is a volume that changes with time.",
    "Take the wrong one and the commutator between the two drifts. Then you've lost the uncertainty relation, and with it any claim that the description is quantum."],then:[
   {q:"Does that change the known results?",tech:true,a:["Not for diffusion in the field alone. There we recover Starobinsky's equation. It matters once you ask about the state in phase space, because the purity needs the correct pair."]},
   {q:"Why only one Lindblad operator?",tech:true,a:["The average couples to one collective mode of the incoming shell, and that mode arrives in a pure state. So the noise matrix for the field and the momentum has rank one. That's a compact way of saying that the friction and the diffusion can't be separated."]}]},
  {q:"Does it change what we'd see in the sky?",a:["Not by itself. We worked with a field that doesn't interact, on a background that expands at a steady rate. For light fields, that puts the standard method on a quantum footing.",
    "The place to look for a difference is a field that interacts, with itself or with gravity. The paper ends there."],then:[
   {q:"What might be different?",a:["The rare, extreme fluctuations. Those decide things like how many small black holes form in the early universe. Our equation is exactly of the classical type only because the field is free. Once it interacts, extra quantum terms should appear.",
     "I can't tell you how big they are. That needs its own calculation."]},
   {q:"Isn't a field that doesn't interact too simple?",a:["It's simple on purpose. You can solve it exactly, so if our construction disagreed with the known answer, we'd see it straight away. Then you change one thing at a time."]}]}]},

 {id:"dimers",short:"the proteins",url:x("2605.00027"),q:"The glowing proteins",a:["Venus is a yellow fluorescent protein, used to label things inside living cells. If you join two of them, light absorbed by one can be shared by both, for a moment.",
   "That was already known from experiments at room temperature, which is the surprising part. We wanted to work out how strong the link is, and why it shows up at all in something so warm and wet."],more:[
  {q:"Why is it surprising?",a:["Heat scrambles this kind of sharing very quickly. In photosynthesis, there's a well-known protein with links about three times stronger than this one, and to see the effect clearly in it, people cooled it to 6 kelvin.",
    "The Venus pair shows it on the bench. So the strength of the link can't be the whole explanation."],then:[
   {q:"What is the explanation?",a:["Timing. The two proteins share the light at the instant it is absorbed, and that leaves its mark on the colour. The scrambling is fast, but it comes after.",
     "So there are two questions that people tend to mix up. One is whether the link exists when the light arrives. The other is how long the sharing lasts. A yes to the first doesn't need a long answer to the second."],then:[
    {q:"How long does the sharing last?",a:["Less than a tenth of a picosecond in our simulations. After that the energy sits on one protein or the other, and any further move is a random hop."]},
    {q:"Doesn't the water get in the way?",a:["It would if it had time. Water weakens electric forces enormously once its molecules have turned to face the charge, but that takes about eight picoseconds. When the light is absorbed, only the electrons in the water have responded.",
      "So the link that matters is the one before the water catches up."]}]},
   {q:"I'd heard that the protein protects it.",a:["That's the other proposal. Each protein is a barrel with the light absorber inside, and the barrel does calm things down.",
     "We don't rule it out. Our point is that the timing argument works however good or bad the shielding is, so the link showing up isn't evidence for the shielding."],then:[
    {q:"What would be evidence for it?",a:["You'd have to look at how long the sharing lasts, and compare it with and without the barrel. The size of the link, or the fact that you can see it, doesn't separate the two ideas."]}]}]},
  {q:"How strong is the link?",a:["About 33 inverse centimetres. That's roughly a sixth of the heat energy at room temperature, so it isn't large. It splits the colour the pair absorbs into two, about 66 apart."],then:[
   {q:"How do you get a number like that?",a:["In two steps. Quantum chemistry gives you the shape of the electron cloud that responds to the light. A simulation of the whole pair, moving at room temperature, tells you where the two clouds are.",
     "We took a thousand snapshots over a nanosecond and worked out the link in every one."],then:[
    {q:"Why so many snapshots?",a:["Proteins wobble, and the link depends on distance and angle. With one snapshot you'd have a number and no idea whether it was typical. It turns out to be steady, to within about 5 per cent, because the join between the proteins keeps them docked."]},
    {q:"Could you do it more simply?",a:["You can replace each cloud with an arrow. Two arrows, one distance, one line of algebra, and you get about 28. The full shape adds 19 per cent.",
      "So the simple version is a good guess here. It gets worse as the proteins get closer, because then the shape of the cloud starts to matter."]},
    {q:"Which level of theory did you use?",tech:true,a:["DLPNO-STEOM-CCSD for the site energy and the transition density. The anionic chromophore has appreciable double-excitation character, and that's where TDDFT goes wrong: it puts the bright state too far to the blue.",
      "We get 523.9 nanometres, against a measured maximum near 515, and checked it against a calculation with triples."]}]},
   {q:"What are you least sure about?",a:["The surroundings. We treat the water as one uniform medium, and next to a protein it isn't uniform. A model with every atom responding could move the number.",
     "The main conclusion depends on the fast electronic response of the surroundings, and that's the part we're more confident in."]}]},
  {q:"Is this quantum biology?",a:["What would you count as quantum biology?"],pose:true,then:[
   {q:"A quantum effect inside something living.",a:["Then a sceptic would say that everything counts, because chemistry is quantum. What's less ordinary is that two separate molecules act as one when they absorb light, at room temperature. Experiments on the Venus pair show that."]},
   {q:"Life using a quantum effect to its advantage.",a:["Then no, not on this evidence. This is a pair that people engineered in a lab. The paper is about whether the effect survives, and how strong it is. It doesn't claim that a cell gains anything from it."]},
   {q:"I'm not sure it means anything.",a:["It helps to split it. One claim is that a quantum effect is present. The other is that it does something useful. The first can be measured, and this paper is about the first."]}]}]},

 {id:"lockdown",short:"Cosmic Lockdown",url:x("2512.14204"),q:"Cosmic Lockdown",a:["Picture a field that fills space and has two valleys to settle in. The deeper one is the true vacuum. The shallower one is a false vacuum. It looks stable from the inside, but it isn't the lowest state there is.",
   "A quantum field in the false one can tunnel out. Nearly every calculation of that treats the field as completely isolated. Nothing in the real universe is, so we asked what changes when it isn't. What would you expect the surroundings to do?"],pose:true,then:[
   {q:"Help it escape.",a:["That's reasonable. Heat helps you over a wall, so more contact ought to mean more escapes. Here it goes the other way. The surroundings keep picking up which valley the field is in, and that cuts the link that tunnelling depends on.",
     "So the field stays where it is. That's the lockdown."]},
   {q:"Hold it in place.",a:["Yes. The surroundings keep picking up which valley the field is in. Tunnelling needs a link between the two valleys, and that information destroys it.",
     "So the field stays where it is. That's the lockdown."]},
   {q:"I have no idea.",a:["It isn't obvious. Heat helps you over a wall, so you might think that more contact means more escapes. But tunnelling needs a quantum link between the two valleys, and the surroundings destroy it by picking up which valley the field is in.",
     "So the field stays where it is. That's the lockdown."]}],more:[
  {q:"Is it locked for good?",a:["There are two ways out of a valley. You can go through the barrier or over the top. The lockdown closes the first one.",
    "The second stays open, because the surroundings also jostle the field. But we estimated how often that works, and it's exponentially rare."],then:[
   {q:"So the surroundings block it and push it?",a:["Yes, and that's why you have to keep the two routes separate. The same contact that shuts the way through also provides the kicks for the way over. In our case the kicks are far too weak to make up for it."]},
   {q:"Is that the quantum Zeno effect?",a:["It is. If you check on a quantum system often enough, it can't get away from the state you keep finding it in. We think of someone doing the checking, but it doesn't take a person. Any interaction that carries off the information will do."],then:[
    {q:"But in the rare-paths paper it helps.",met:"paths",a:["There, the random shifts from being measured are big enough, compared with the valleys, to carry the particle across now and then. That's the opposite effect, called anti-Zeno.",
      "Here the valleys get deeper as space expands, so the shifts count for less and less."]},
    {q:"Can I see it in the room?",a:["Yes. Turn up the environment and watch the bridges over the ridge. They come apart in the middle, and that's the link going. Then look at the odds. They hardly move."],go:["lockdown"]}]}]},
  {q:"So the surroundings decide which valley?",a:["No, and that's the distinction the paper is built on. One process picks the valley, and another one keeps the field there. The surroundings do the second.",
    "The first is about speed. As space expands, the barrier goes up. If that's slow, the field has time to find the deeper valley. If it's fast, the barrier is there before the field can adjust, and it's caught spread over both."],then:[
   {q:"Fast compared with what?",a:["Compared with the mass of the field. A field heavier than the expansion rate keeps up and ends in the true vacuum almost every time. A lighter one lags behind and ends in the false one much more often."]},
   {q:"How do you know the surroundings don't matter there?",a:["We turned them up and down and watched two numbers. The chance of being in the false vacuum stayed almost the same. The purity, which tells you how quantum the state still is, dropped faster and faster.",
     "So the same knob moves one and not the other. That's how you know they're separate."]},
   {q:"If it's caught spread over both, what happens?",a:["The surroundings turn that into one or the other, at random. In any single history the field ends up in one valley. If you take all the histories together, you get the odds."],then:[
    {q:"So the false vacuum could last?",a:["In this model, yes. Inflation can end with the field in the false vacuum more often than you'd expect, and once it's there, it has no quick way out."]}]}]},
  {q:"Are we living in a false vacuum?",a:["Possibly. If you take what we've measured about the Higgs field and assume there's nothing new up to very high energies, a second, deeper valley appears. That's a big assumption.",
    "Our paper doesn't settle it. We used a simple field with two valleys, to see how the mechanism works."],then:[
   {q:"What would happen if it changed?",a:["The masses of particles and the forces between them would be different. Atoms as we know them wouldn't survive it. It's an unsettling thought.",
     "But the usual estimate for how long our vacuum lasts is vastly longer than the age of the universe."]},
   {q:"Does the lockdown make us safer?",a:["It points in that direction. Those estimates treat the Higgs field as isolated, and everything at least feels gravity. If contact like that suppresses tunnelling, the isolated calculation overstates the danger.",
     "I wouldn't put a number on it. We haven't done that calculation for the Higgs."]},
   {q:"Has this been tested?",a:["No. It's a theoretical result about a model. The closest thing is the quantum Zeno effect itself, which has been seen in the lab with trapped ions."]}]},
  {q:"What are the surroundings, exactly?",tech:true,a:["A continuum of massive spectator fields, coupled to ours by a quartic interaction. With the right spectrum of masses, the master equation becomes local in time, and it takes GKLS form with pure dephasing in the field.",
    "We also looked at a single spectator field, where the memory doesn't go away."],then:[
   {q:"How do you get from a field to one variable?",tech:true,a:["We average over a fixed comoving volume and drop the gradients. That leaves one field and its momentum, with a time-dependent Hamiltonian. The potential term grows as the cube of the scale factor, and that's what deepens the valleys."]},
   {q:"What does your approximation miss?",tech:true,a:["Anything that needs structure in space. The textbook picture of vacuum decay is a bubble that appears and grows, and one averaged variable can't show you a bubble. What we can follow is how the field in one patch chooses and then stays."]}]}]},

 {id:"paths",short:"rare paths",url:x("2411.00490"),q:"Hunting rare quantum paths",a:["Some events are rare and quick. A molecule keeps one shape for a very long time, then flips to another in almost no time at all. Simulate it and wait, and you spend nearly everything watching nothing happen.",
   "Chemists got around that with a method called path sampling. We extended it to quantum systems that are in contact with their surroundings."],more:[
  {q:"How do you catch something rare?",a:["You start from one success. Take a path that does cross, pick a moment on it, give the particle a small kick, and run it forwards and backwards from there. If the new path also crosses, it becomes your next starting point.",
    "Then you do it again, thousands of times. You're moving from one crossing to the next, and you never sit through the waiting."],then:[
   {q:"Isn't that cheating?",a:["It would be, if you kept whatever you liked. There's a rule for when to accept a new path, and it makes sure each kind of crossing turns up as often as it would if you'd waited. You skip the waiting. You don't change the odds."],then:[
    {q:"What's the rule?",tech:true,a:["A Metropolis acceptance on the path probability. The quantum version needs care, because the stochastic Schrödinger equation doesn't obey detailed balance. The backward segments have to be weighted explicitly, or you'd keep paths that would almost never happen."]}]},
   {q:"How do you get the first one?",a:["In the room, we put the particle on top of the ridge and let it run down both ways. Join the two halves and you have a path that crosses. It may be an unlikely one, but after enough steps the method forgets where it started."]},
   {q:"How do you turn that into a rate?",a:["You cut the crossing into stages. You ask how often a path that reached one line goes on to reach the next, and multiply the answers. Each stage is common enough to measure, even though the whole thing isn't."]}]},
  {q:"What did you learn from the quantum version?",a:["At low temperature, the quantum particle crosses far more often than the classical one. At the coldest setting it was about sixteen times more often.",
    "What do you think gets it across?"],pose:true,then:[
   {q:"Tunnelling. It goes through the wall.",a:["That was the obvious candidate, so we checked it. If you take away the surroundings, so that only plain tunnelling is left, the rate drops by a factor of about 25.",
     "So the surroundings are doing most of the work, and they aren't doing it by heating the particle over the top."],then:[
    {q:"Then how?",a:["They act like a stream of measurements of where the particle is. Each one shifts it slightly, at random, and most of the time the shifts cancel. Once in a long while, enough of them go the same way, and the particle is carried across."]},
    {q:"What does plain tunnelling look like?",a:["Slow and strange. The state spreads over both valleys at once, and halfway through it really is in a combination of left and right. In the crossings we found, the particle stays in one lump nearly the whole way, and it's quick."]}]},
   {q:"The surroundings push it.",a:["Yes, but not in the way heat does. They act like a stream of measurements of where the particle is. Each one shifts it slightly, at random, and most of the time the shifts cancel.",
     "Once in a long while, enough of them go the same way, and the particle is carried across. It's called an anti-Zeno effect."],then:[
    {q:"What's the difference from heat?",a:["A classical particle in a heat bath gets kicks in its speed. Its position only changes because it's moving. Here the position itself can be shifted. The classical equation has nothing that does that."]},
    {q:"Anti-Zeno? What's Zeno?",a:["Zeno's arrow: if you look at it at every instant, it never seems to move. In the quantum version, checking on something often enough really does stop it. Anti-Zeno is when the checking helps it along instead."]}]}]},
  {q:"Could that be a flaw in the equation?",a:["It could be, in part. The equation was derived for warm surroundings, and we used it at low temperature. In the tunnelling paper, we tried a modified equation, and the extra crossings at the very lowest temperatures weren't there any more.",
    "The quantum particle still beat the classical one. So I'd trust the advantage more than I'd trust its exact size when it's very cold."],then:[
   {q:"Why use it, then?",a:["Because the point of this paper was the method, and this is the standard equation to test it on. The method doesn't care which equation you give it. If you have a better one, it samples that."]},
   {q:"Tell me about the modified equation.",a:["That belongs to the tunnelling paper, so we can carry on there."],to:"tunnelling"}]},
  {q:"Is this useful for chemistry?",a:["That's the aim. This was one particle and two valleys, a test of the method. What I'd like to see is a real reaction at low temperature, the kind that a classical simulation says shouldn't happen."],then:[
   {q:"What stands in the way?",a:["Size. The quantum state gets more expensive to follow with every part you add, and you need thousands of paths. It's the same obstacle that made us try a quantum computer for a related problem."],then:[
    {q:"You tried a quantum computer?",a:["We did. It's a different paper, and it also goes after rates."],to:"circuit"}]}]}]},

 {id:"circuit",short:"the quantum computer",url:x("2412.17229"),q:"The quantum computer",a:["We used one to measure a rate: how often a system goes from one state to another. Usually you follow a curve over time and read the rate from its slope.",
   "We found a way to measure the slope directly. You don't need to measure the curve, and you don't need to fit anything."],more:[
  {q:"Why is the slope better?",a:["To get a slope from the curve, you have to take the difference between points that are tiny and noisy, and mostly you get noise.",
    "If you measure the slope directly, you skip that. In our test problem it also comes out as the machine's reading times a small number we know, so the scatter shrinks too. We think that's part of why it works."],then:[
   {q:"Did it turn out that way?",a:["Yes, more clearly than I'd have liked. On the IBM machine, the points for the curve scatter far above the true answer. The points for the slope follow the predicted shape, with a small shift.",
     "Both are on the walls of the room, facing each other."],then:[
    {q:"What causes the shift?",a:["Errors in the gates, as far as we can tell. You can see it at time zero, where the slope should be exactly zero and the machine reads slightly below. We didn't correct for it."]},
    {q:"Why publish the bad half?",a:["Because the comparison is the result. It's the same machine and the same problem, with two ways of asking the question. If we'd left out the curve, you'd have no way of knowing that the slope was the better thing to ask for."]}]},
   {q:"How do you measure a slope?",tech:true,a:["You move the time derivative onto the operator. The generator acting on the observable splits into a few terms, and each one is the expectation value of a parameter-tuned process at a single time. You run those circuits independently and add up the results."]}]},
  {q:"Couldn't a laptop do that?",a:["This one, yes, in no time. We picked a problem with a known answer, so that we could tell whether the machine was right.",
    "The case for it is how the cost grows. Take one particle in three dimensions on a fine grid. To store its state directly, a normal computer needs about a billion billion numbers. The circuit needs 61 qubits, and a few more that you reuse."],then:[
   {q:"There are machines with more than 61 qubits.",a:["There are. The number of qubits isn't the hard part. Each gate has a chance of going wrong, and a problem of that size needs far more gates than the circuit we ran. Ours was already pushing it with six qubits."],then:[
    {q:"So when will it be useful?",a:["I don't know, and I'd be careful with anyone who gives you a date. You need better gates, some form of error correction, and a shorter circuit for the part that handles the surroundings. The third one is something theorists can work on."]}]},
   {q:"Is that a fair comparison?",a:["Partly. It's fair against storing everything directly. There are cleverer classical methods that don't, and the rare-paths paper is about one of them. A quantum computer has to beat the best of those, and we don't claim that it has."]}]},
  {q:"What does it have to do with chemistry?",a:["The question is the same. A reaction is a system going from one state to another, and chemists want the rate. We tried the method on a particle in a heat bath, which is a first step towards that. It was run on a simulated 11-qubit machine, not a real one.",
    "It caught both parts: the quick settling at the start, and the steady rate afterwards."],then:[
   {q:"Why not run that one on the real machine?",a:["The circuit is much longer. It takes thousands of small time steps to follow the particle, and a real machine would have lost the signal long before the end."]}]}]},

 {id:"sound",short:"sound",url:x("2412.17045"),q:"The Sound of Decoherence",a:["A quantum state in contact with its surroundings is written as a table of numbers. The entries on the diagonal are ordinary odds. The ones off the diagonal are the quantum part, and each of those belongs to a pair of energy levels.",
   "You have a pair of ears. So one level of each pair goes to the left and the other to the right, and higher energy means a higher note."],more:[
  {q:"What does it sound like?",a:["At first your two ears hear different things, and the sound has movement in it. Then the surroundings go to work, the entries off the diagonal fade, and both ears settle on the same chord.",
    "That's the change from quantum to classical, and you can tell when it has happened without knowing any of the mathematics."],go:["sound"],then:[
   {q:"Where does the movement come from?",a:["Each pair of levels has a phase that turns, faster when the levels are further apart. When two levels are very close, it turns slowly enough to hear as a pulse. In a double well, that slow pulse is the particle tunnelling back and forth."],then:[
    {q:"So I can hear tunnelling?",a:["You can hear its rhythm. If you raise the barrier, the pulse slows down, just as the tunnelling does. Then the heat bath takes it away."]}]},
   {q:"Would it work without headphones?",a:["Only partly. The chord changes, so you'd notice something. But the quantum part is in the difference between your ears, and a pair of speakers mixes the two before they reach you."]}]},
  {q:"Is it science or art?",a:["Which would you prefer?"],pose:true,then:[
   {q:"Science.",a:["Then judge it as a plot that you listen to. The rule is fixed in advance: the energy sets the pitch, and the size of the entry sets the loudness. We don't adjust it to make it pleasant. You can run the code and get the same sound."]},
   {q:"Art.",a:["Other people have taken it that way, and there's a long history of it. The paper keeps to one fixed rule, because once you change notes for the sake of beauty, you can't trust what you hear."]},
   {q:"Does it have to be one?",a:["No. The rule is strict, so in that sense it's a measurement. What people take from it is up to them. I think of it mainly as a way to build intuition for something you can't picture."]}]},
  {q:"Did you learn anything by listening?",a:["The paper doesn't claim a discovery made by ear. What it gives you is another way in. A plot of the table changes in a hundred places at once and your eye has to choose. Your ears take in the whole thing together."]},
  {q:"Does it always end in a dull chord?",a:["No. The second example goes the other way. You take a chain of spins and drive it at its two ends in just the right way. Then the surroundings push it into an ordered twist, called a spin helix.",
    "So contact with the outside isn't always what destroys order. If you design it well, it can build some."],then:[
   {q:"Is that in the room?",a:["No, the room only has the double well. The recordings are on our YouTube channel, Open Quantum Sonification."]},
   {q:"What does the driving do?",tech:true,a:["It acts on the boundary spins of an XXZ chain through two Lindblad operators, built so that the helix is a steady state of the whole chain. The ends fix the twist, and dissipation removes everything else. The result is a pure state, which is rare for something driven by its surroundings."]}]}]},

 {id:"tunnelling",short:"tunnelling",url:x("2312.12101"),q:"Tunnelling through a wall",a:["There are two ways to get from one valley to the next. You can borrow enough heat to go over the wall, or, if you're quantum, you can go through it. When it's warm, the first way wins. When it's cold, only the second is left.",
   "Both limits are well understood. The changeover between them is harder, and that's where we looked."],more:[
  {q:"What did you do?",a:["We put a quantum particle and a classical one in the same valleys, with the same friction and the same heat, and counted crossings. Then we changed the temperature and how strongly the surroundings grip the particle."],then:[
   {q:"Who wins?",a:["When it's warm, it's close to a draw. Both of them mostly go over, and being quantum hardly matters. As it cools down, the classical one stops crossing and the quantum one keeps going."],go:["tunnelling"],then:[
    {q:"Is there a moment where it switches?",a:["Not a sharp one. In between, a single crossing can be a bit of both: the heat lifts the particle part of the way up, and it goes through where the wall is thinner. That's what makes the middle hard to describe with a formula."]}]},
   {q:"What does a crossing look like, up close?",a:["We looked at the Wigner function, which is a map of position and speed together. While the particle crosses, parts of the map go negative. No ordinary probability can do that, so it marks the moment as quantum.",
     "The spikes line up with the crossings, and you see it best when it's cold."]},
   {q:"Does stronger friction slow it down?",a:["Not always. With hardly any contact, the particle can't pick up the energy it needs. With a lot, it wades through treacle. The fastest crossing is somewhere in between, and that's true for classical particles too."]}]},
  {q:"Where does this happen in real life?",a:["Hydrogen moving through metals is a good example. When it's warm, it hops from site to site. Cool it down and the hopping dies out, but the hydrogen still moves, because it tunnels. People have also looked at protons tunnelling in DNA."],then:[
   {q:"In DNA? Does it matter?",a:["That's an open question, and it isn't one we answered. A proton in the wrong place could cause a copying error. Whether tunnelling makes that more likely, in a warm cell, depends on just the kind of competition we were looking at."]},
   {q:"Could you build your version in a lab?",a:["The wall in our model was chosen with that in mind. It's a bowl with a bump in the middle, and you can make that for cold atoms with a trap and a laser beam."]}]},
  {q:"Where does the model break down?",a:["Near absolute zero. The standard equation assumes the surroundings are warm. Cool them too far and one term grows without limit, as if something were measuring the particle's momentum with endless precision.",
    "Then the particle doesn't settle into the right state. It spreads out all over the place."],then:[
   {q:"What did you do about it?",a:["We asked for one thing: a particle in a simple bowl should settle at the temperature of its surroundings, however cold they are. That condition gives you a different equation, and the runaway term is gone."],then:[
    {q:"Is it better everywhere?",a:["No. It's better when it's very cold. For most other settings, the standard one is closer to the right answer. The new one treats each valley as a bowl, so it misses what tunnelling does to the final state."]},
    {q:"Did it change your results?",a:["One of them. With the standard equation, the crossings went up again at the very lowest temperatures. With ours, they didn't. So that rise probably came from the equation and not from the physics.",
      "The rest held up. When it's cold, the quantum particle still crosses more often than the classical one."],then:[
     {q:"But the rare-paths paper relies on that effect.",met:"paths",a:["It uses the standard equation, so the size of the effect at its coldest setting deserves some caution. The mechanism is there in the equation, and the sampling method works either way. How strong it is in a real heat bath is a separate question."]}]},
    {q:"What's the condition, formally?",tech:true,a:["That the Gibbs state of a harmonic oscillator is a fixed point of a Lindblad equation with one linear operator. The width of the state then has to be the quantum thermal width, which stays finite at zero temperature. In the free-particle limit you get the usual model back."]}]}]},
  {q:"How can it go through a wall at all?",a:["A quantum particle isn't a small ball. It's described by a wave, and a wave doesn't stop dead at a wall. It fades inside. If the wall is thin enough, some of it is left on the other side, and that's your chance of finding the particle there."],then:[
   {q:"Does it borrow energy to do that?",a:["People often say so, but no. With no heat around, its energy is the same before and after. In the room, turn the heat right down and press Follow one. The bars that light up are mostly below the top of the wall, and the particle can still change side."]},
   {q:"Why don't I walk through walls, then?",a:["The wave fades faster the heavier you are and the thicker the wall is. For a proton and a gap the size of an atom, it's a real effect. For you and a door, the number has so many zeros that writing it down wouldn't help."]}]}]},

 {id:"jumps",short:"jumps or noise",url:x("2203.11530"),q:"Quantum jumps or noise",a:["Suppose a quantum system leaks something into its surroundings, and you catch it. If you count clicks, the state changes in sudden jumps. If you record a continuous, noisy signal, it gets nudged all the time.",
   "It's the same system and the same leak. If you average over many runs, the two agree exactly. We wanted to know how different the single runs are."],more:[
  {q:"Which one is really happening?",a:["Suppose nobody catches what leaks out. Would you say it still jumps?"],pose:true,then:[
   {q:"Yes. It must do one or the other.",a:["Then you'd have to say which one, and nothing about the system can tell you. Every measurement on the system alone gives the same result for both.",
     "Some people do propose that one of these stories is a law of nature, as a way to explain collapse. That's a further claim, and it needs its own evidence."]},
   {q:"No. The jumps come from the detector.",a:["That's close to how I use it. The jumps belong to the system and the detector together. Leave out the record, and the best description you have is the average, with no jumps in it."],then:[
    {q:"But detectors do click.",a:["They do, and each click tells you something, so your description has to change suddenly. With a different detector you'd get a different record, and the changes would be smooth. Both are correct for the experiment you did."]}]},
   {q:"Does it matter?",a:["Not for the average. It does if you want to react to what you see, to steer the system while it runs, for example. Then your next move depends on the record, and it matters what kind of record you have."]}]},
  {q:"How different are the single runs?",a:["We started from the simplest state there is, a single smooth hill. With continuous noise it stays a smooth hill for ever. Its position wanders at random, but its shape changes in a way you can predict in advance.",
    "Jumps don't respect that. After a jump, the hill can have dents and rings, and parts of it can go negative."],then:[
   {q:"What does negative mean?",a:["The hill is a map of position and speed together. You can't know both exactly, so it isn't a true probability. Where it goes below zero, no classical picture could give the same results. Anything you can actually measure still has positive odds."]},
   {q:"Do jumps always spoil the shape?",a:["No, it depends on what leaks. Start the oscillator in the state closest to a classical swing and let it lose energy one quantum at a time. It keeps its shape, and a jump doesn't change it at all. Start with a squeezed hill, and the first jump does something you can see."]},
   {q:"And they still average to the same thing?",a:["Exactly the same. The dents turn up in different places in different runs, and they fill each other in. You can try it in the room: guess which one jumps, then average 200 runs of each."],go:["jumps"]}]},
  {q:"What was new in the paper?",a:["A cheaper way to follow the jumps. For continuous noise, everything was already simple: you track the centre of the hill and its width, and that's all. The jumping state gets complicated, so it looked as if you needed the full quantum state.",
    "You don't, for this kind of system. One small matrix, two by two, holds enough to rebuild the whole thing."],then:[
   {q:"Which kind of system?",a:["Anything that behaves like a spring, with a leak that is simple in the same sense. That covers a lot of optics and small vibrating devices. A double well is outside it."]},
   {q:"How does the matrix do that?",tech:true,a:["It's the linearised flow of an effective non-Hermitian Hamiltonian. Between jumps, a Hagedorn wavepacket stays a Hagedorn wavepacket under that flow. A jump applies an operator linear in position and momentum, so it only mixes neighbouring excitations. The state is a finite sum, and the flow carries the coefficients."]}]},
  {q:"Did this lead to the later papers?",a:["The continuous version runs through nearly all of them. Tunnelling, the rare paths and Cosmic Lockdown all follow single noisy runs. The inflation paper uses both, and shows that different measurements give you different random walks."],then:[
   {q:"Why continuous noise and not jumps?",a:["A double well turns a simple hill into something complicated anyway, so the neat shortcut for jumps is lost. And a heat bath that keeps nudging the particle is closer to the continuous picture."]}]}]}];
