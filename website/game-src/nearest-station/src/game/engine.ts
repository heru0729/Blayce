// Bayesian inference over all stations: each answer reweights every
// station by how well it matches, and the next question is chosen by
// expected information gain (with a conversational category rotation).
// Candidates, suspects and guesses are station groups (see
// StationGroup): rows split by operator at one interchange share one
// probability mass, so the game never has to tell apart two names for
// the same station front, and either name counts as a hit.

import { QUESTIONS, questionNoise, type Question } from "./questions";
import { LANDMARKS, landmarkMinutes, type Landmark } from "./landmarks";
import {
  STATIONS, STATION_GROUPS, clamp, distKm, sig,
  type Station, type StationGroup,
} from "./stations";

export type Answer = "yes" | "probYes" | "dunno" | "probNo" | "no";
export type GuessFeedback = "veryNear" | "near" | "far";

// Precomputed p(yes) per question per station, plus the binary entropy of
// the yes-answer probability under the answer-noise model below, so the
// information gain of every question can be computed exactly over all
// stations: gain = h(predYes) - sum_i w_i * h(q_i).
// Noise is per question: hard facts (operator, line count) are trusted
// almost fully, while soft heuristic questions (facilities, impressions)
// only nudge the posterior — treating their modelled p as fact is what
// used to crush the true station among hundreds of urban look-alikes.
// QY: P(yes answer | station) under the noise model. The raw p is
// recovered from it when an answer is applied.
const QY: Float32Array[] = [];
const HQ: Float32Array[] = [];
for (const q of QUESTIONS) {
  const noise = questionNoise(q);
  const qy = new Float32Array(STATIONS.length);
  const hq = new Float32Array(STATIONS.length);
  for (let i = 0; i < STATIONS.length; i++) {
    const s = STATIONS[i];
    const p = s ? q.p(s) : 0.5;
    const yes = (1 - noise) * p + noise * (1 - p);
    qy[i] = yes;
    hq[i] = yes > 0 && yes < 1 ? -yes * Math.log(yes) - (1 - yes) * Math.log(1 - yes) : 0;
  }
  QY.push(qy);
  HQ.push(hq);
}
const Q_INDEX = new Map(QUESTIONS.map((q, i) => [q.id, i]));

// Coarse geographic cells (~130km) for the opening-phase region bonus:
// a question earns extra score by how much its answer tells us about
// which cell the station is in (mutual information between the answer
// and the cell), so the first few questions cut the country into
// regions instead of spending themselves on operator/line facts that
// repeat in every city. Prefecture/line names are never asked; this
// only re-ranks the existing indirect questions.
const CELL_OF = new Int32Array(STATIONS.length);
let CELL_COUNT = 0;
{
  const ids = new Map<string, number>();
  for (const s of STATIONS) {
    const key = `${Math.floor(s.lat / 1.2)}/${Math.floor(s.lon / 1.5)}`;
    let id = ids.get(key);
    if (id === undefined) {
      id = ids.size;
      ids.set(key, id);
    }
    CELL_OF[s.idx] = id;
  }
  CELL_COUNT = ids.size;
}

// Lazily cached estimated minutes from every station to a landmark, so a
// landmark question's gain can be scored over all stations like the pool.
const LM_MINUTES = new Map<string, Float32Array>();
function minutesTo(lm: Landmark): Float32Array {
  let arr = LM_MINUTES.get(lm.id);
  if (!arr) {
    arr = new Float32Array(STATIONS.length);
    for (let i = 0; i < STATIONS.length; i++) {
      const s = STATIONS[i];
      arr[i] = s ? landmarkMinutes(lm, s) : 999;
    }
    LM_MINUTES.set(lm.id, arr);
  }
  return arr;
}

// The p models are heuristics, so answers are treated as noisy: a single
// answer that contradicts the model must not crush the true station.
// "たぶん" answers count for less, scaled by the question's reliability.
function answerLikelihood(ans: Answer, noise: number, probScale = 1): (p: number) => number {
  // probScale tunes how much a tentative "たぶん" answer counts:
  // prob is P(the player's lean matches the true state), so scaling
  // its distance from 0.5 strengthens/weakens tentative answers.
  const baseProb = Math.min(0.88, Math.max(0.6, 0.92 - 1.6 * noise));
  const prob = Math.min(0.95, Math.max(0.5, 0.5 + (baseProb - 0.5) * probScale));
  switch (ans) {
    case "yes": return (p) => (1 - noise) * p + noise * (1 - p);
    case "probYes": return (p) => prob * p + (1 - prob) * (1 - p);
    case "dunno": return () => 1;
    case "probNo": return (p) => (1 - prob) * p + prob * (1 - p);
    case "no": return (p) => noise * p + (1 - noise) * (1 - p);
  }
}

export interface Candidate {
  /** The station group this candidate is (one entry per place). */
  group: StationGroup;
  /** Highest-probability member, for coordinates/details. */
  station: Station;
  /** Posterior mass of the whole group. */
  prob: number;
}

/** A group in the endgame focus set, with within-group member shares. */
interface FocusGroup {
  group: StationGroup;
  weight: number;
  /** Posterior share of each member within the group (sums to 1). */
  memberWeights: number[];
}

/** One posterior snapshot for the UI: suspects list, map points, meters. */
export interface CandidateView {
  /** Top suspects, most likely first. */
  top: Candidate[];
  /** Wider candidate set for the map heatmap, most likely first. */
  points: Candidate[];
  concentration: number;
  scene: SceneAttrs;
  /** Effective candidate count exp(entropy): "about N places left". */
  effective: number;
  /** Answers that carried information (everything except "dunno"). */
  informative: number;
}

export interface SceneAttrs {
  sea: number; // 0..1 how coastal the inferred station feels
  mountain: number;
  urban: number;
  snow: number;
  warm: number;
  island: number;
  rural: number;
}

/** One answered question, kept for the result screen's evidence list. */
export interface LoggedAnswer {
  question: Question;
  ans: Answer;
}

/**
 * All-player aggregate learning: per station group, per question,
 * [yesCount, noCount] collected anonymously (counts only, no
 * per-play rows). See worker/ and learning.ts.
 */
export type AggregateStats = Record<string, Record<string, [number, number]>>;

/** A past play used as a mild prior (device-local learning). */
export interface LearnedPlayLike {
  groupId: number;
  answers: Array<{ id: string; ans: Answer }>;
}

interface Snapshot {
  logW: Float64Array;
  asked: string[];
  askedSet: Set<string>;
  groupCounts: Map<string, number>;
  lastCategory: string | null;
  guessesMade: number;
  questionsAtLastGuess: number;
  minSinceGuess: number;
  guessedGroupIds: number[];
  question: Question;
  informativeCount: number;
  decisiveCount: number;
  synthCount: number;
  duelCountAtLastGuess: number;
  landmarkThresholds: Map<string, number[]>;
  answerLogLength: number;
}

export class Game {
  // Mild population prior: a nearest station is likelier where stations
  // (and people) are dense. (Set in the constructor; see priorWeight.)
  private logW: Float64Array;
  readonly asked: string[] = [];
  private askedSet = new Set<string>();
  private skippedSet = new Set<string>();
  private groupCounts = new Map<string, number>();
  private lastCategory: string | null = null;
  guessesMade = 0;
  informativeCount = 0;
  /** Endgame head-to-head (duel) questions answered so far. */
  private decisiveCount = 0;
  /** Synthesized threshold deciders answered (capped separately). */
  private synthCount = 0;
  private duelCountAtLastGuess = 0;
  /** Landmark id -> thresholds (minutes) already asked about it. */
  private landmarkThresholds = new Map<string, number[]>();
  private readonly landmarksEnabled: boolean;
  /** Weight of the opening-phase region-information bonus (see CELL_OF). */
  private readonly regionBonus: number;
  private readonly regionGainWeight: number;
  /** Exponent applied to answer likelihoods (<1 softens every answer). */
  private readonly temper: number;
  /** Announce guesses a few questions earlier than the default timing. */
  private readonly guessEarly: number;
  /** Scales every question's answer noise (<1 trusts answers more). */
  private readonly noiseScale: number;
  /** Scales how much tentative "たぶん" answers count. */
  private readonly probScale: number;
  /** Aggregate counts indexed by question id for answer-time lookup. */
  private readonly aggregateByQuestion = new Map<
    string,
    Array<{ groupId: number; yes: number; no: number }>
  >();

  /** Every answer this game, in order (for evidence + learning). */
  readonly answerLog: LoggedAnswer[] = [];

  constructor(
    opts: {
      landmarks?: boolean;
      learned?: LearnedPlayLike[];
      regionBonus?: number;
      regionGainWeight?: number;
      priorWeight?: number;
      temper?: number;
      guessEarly?: number;
      noiseScale?: number;
      probScale?: number;
      aggregate?: AggregateStats;
    } = {},
  ) {
    this.landmarksEnabled = opts.landmarks ?? true;
    this.regionBonus = opts.regionBonus ?? 4;
    this.regionGainWeight = opts.regionGainWeight ?? 0.3;
    this.temper = opts.temper ?? 1;
    this.guessEarly = opts.guessEarly ?? 0;
    // Tuned by paired simulation (same targets, same per-question
    // answer noise across variants; 160 games each): trusting
    // answers a little more (noise x0.8) and counting tentative
    // "たぶん" leans more (probScale 1.4) raised hit-within-3 and
    // cut average questions; softening either way, or announcing
    // 1-2 questions earlier, traded hits back for questions.
    this.noiseScale = opts.noiseScale ?? 0.8;
    this.probScale = opts.probScale ?? 1.4;
    if (opts.aggregate) {
      for (const [gid, byQuestion] of Object.entries(opts.aggregate)) {
        const groupId = Number(gid);
        if (!Number.isInteger(groupId) || !STATION_GROUPS[groupId]) continue;
        for (const [qid, counts] of Object.entries(byQuestion)) {
          const [yes, no] = counts;
          if (!(yes + no >= 2)) continue;
          const list = this.aggregateByQuestion.get(qid) ?? [];
          list.push({ groupId, yes, no });
          this.aggregateByQuestion.set(qid, list);
        }
      }
    }
    // 0.45 (raised from 0.28): in simulation the stronger density
    // prior improved hit-within-3 and top-5 on two seeds without
    // adding questions; 0.6 overshot and gave the gains back.
    const priorWeight = opts.priorWeight ?? 0.45;
    this.logW = Float64Array.from(
      STATIONS,
      (s) => priorWeight * Math.log(1 + s.dens10),
    );
    if (opts.learned?.length) this.applyLearnedPrior(opts.learned);
  }

  /**
   * Device-local learning: replay past plays' answers at a mild
   * weight and nudge the known correct groups up, so repeat plays on
   * the same device converge a little faster. Deliberately gentle —
   * a first game (no stored plays) is completely unchanged, and a
   * player thinking of a different station can still override the
   * prior with a few answers. Only the most recent plays count.
   */
  private applyLearnedPrior(plays: LearnedPlayLike[]): void {
    const recent = plays.slice(-10);
    const groupBoost = new Map<number, number>();
    for (const play of recent) {
      groupBoost.set(play.groupId, (groupBoost.get(play.groupId) ?? 0) + 1);
      for (const { id, ans } of play.answers) {
        if (ans === "dunno") continue;
        const qi = Q_INDEX.get(id);
        const q = qi === undefined ? undefined : QUESTIONS[qi];
        const qy = qi === undefined ? undefined : QY[qi];
        if (!q || !qy) continue;
        const noise = questionNoise(q);
        const like = answerLikelihood(ans, noise, this.probScale);
        const weight = 0.2;
        for (let i = 0; i < this.logW.length; i++) {
          const p = ((qy[i] ?? 0.5) - noise) / (1 - 2 * noise);
          this.logW[i] = (this.logW[i] ?? 0) + weight * Math.log(like(p));
        }
      }
    }
    for (const [groupId, times] of groupBoost) {
      const boost = Math.min(2.4, 0.8 * times);
      const group = STATION_GROUPS[groupId];
      if (!group) continue;
      for (const m of group.members) {
        this.logW[m.idx] = (this.logW[m.idx] ?? 0) + boost;
      }
    }
  }
  private questionsAtLastGuess = 0;
  private minSinceGuess = 3;
  readonly guessedGroupIds: number[] = [];
  // One snapshot per answer, taken just before it is applied, so the
  // player can go back and re-answer. Restoring also undoes any guess
  // made after that answer, which keeps the state coherent.
  private history: Snapshot[] = [];
  private postCache: Float64Array | null = null;
  private orderCache: number[] | null = null;
  private groupPostCache: Float64Array | null = null;
  private groupOrderCache: number[] | null = null;

  private invalidateCache(): void {
    this.postCache = null;
    this.orderCache = null;
    this.groupPostCache = null;
    this.groupOrderCache = null;
  }

  /** Station indices sorted by posterior, most likely first (cached). */
  private sortedOrder(w: Float64Array): number[] {
    if (!this.orderCache) {
      const order = Array.from(w.keys());
      order.sort((a, b) => (w[b] ?? 0) - (w[a] ?? 0));
      this.orderCache = order;
    }
    return this.orderCache;
  }

  get questionCount(): number {
    return this.asked.length;
  }

  posterior(): Float64Array {
    if (this.postCache) return this.postCache;
    let max = -Infinity;
    for (const v of this.logW) if (v > max) max = v;
    const out = new Float64Array(this.logW.length);
    let sum = 0;
    for (let i = 0; i < this.logW.length; i++) {
      const v = this.logW[i];
      const e = Math.exp((v ?? 0) - max);
      out[i] = e;
      sum += e;
    }
    for (let i = 0; i < out.length; i++) out[i] = (out[i] ?? 0) / sum;
    this.postCache = out;
    return out;
  }

  /** Posterior mass per station group (members summed), cached. */
  private groupPosterior(w: Float64Array): Float64Array {
    if (this.groupPostCache) return this.groupPostCache;
    const out = new Float64Array(STATION_GROUPS.length);
    for (const s of STATIONS) {
      out[s.groupId] = (out[s.groupId] ?? 0) + (w[s.idx] ?? 0);
    }
    this.groupPostCache = out;
    return out;
  }

  /** Group ids sorted by posterior mass, most likely first (cached). */
  private sortedGroupOrder(gw: Float64Array): number[] {
    if (!this.groupOrderCache) {
      const order = Array.from(gw.keys());
      order.sort((a, b) => (gw[b] ?? 0) - (gw[a] ?? 0));
      this.groupOrderCache = order;
    }
    return this.groupOrderCache;
  }

  /** Focus entries for the given groups, weights optionally renormalized. */
  private focusGroups(
    groupIds: number[],
    w: Float64Array,
    gw: Float64Array,
    normalize: boolean,
  ): FocusGroup[] {
    const mass = groupIds.reduce((a, id) => a + (gw[id] ?? 0), 0);
    return groupIds.flatMap((id) => {
      const group = STATION_GROUPS[id];
      if (!group) return [];
      const groupMass = gw[id] ?? 0;
      return [{
        group,
        weight: normalize && mass > 0 ? groupMass / mass : groupMass,
        memberWeights: group.members.map((m) =>
          groupMass > 0 ? (w[m.idx] ?? 0) / groupMass : 1 / group.members.length,
        ),
      }];
    });
  }

  private toCandidates(
    groupIds: number[],
    w: Float64Array,
    gw: Float64Array,
  ): Candidate[] {
    return groupIds.flatMap((id) => {
      const group = STATION_GROUPS[id];
      if (!group) return [];
      let station = group.members[0] as Station;
      for (const m of group.members) {
        if ((w[m.idx] ?? 0) > (w[station.idx] ?? 0)) station = m;
      }
      return [{ group, station, prob: gw[id] ?? 0 }];
    });
  }

  /** Top candidate groups, most likely first. */
  topK(k: number): Candidate[] {
    const w = this.posterior();
    const gw = this.groupPosterior(w);
    return this.toCandidates(this.sortedGroupOrder(gw).slice(0, k), w, gw);
  }

  /**
   * The answers that most pointed at `group`: each logged answer is
   * scored by how much likelier it is at that group than its opposite
   * (log likelihood ratio under the question model, member-averaged),
   * discounted for "たぶん" answers. Strongest first.
   */
  decisiveAnswers(group: StationGroup, limit = 3): LoggedAnswer[] {
    const scored: Array<{ entry: LoggedAnswer; score: number }> = [];
    for (const entry of this.answerLog) {
      const { question, ans } = entry;
      if (ans === "dunno") continue;
      let p = 0;
      for (const m of group.members) p += question.p(m);
      p = clamp(p / group.members.length, 0.02, 0.98);
      const yesSide = ans === "yes" || ans === "probYes";
      const ratio = yesSide ? p / (1 - p) : (1 - p) / p;
      const confidence = ans === "yes" || ans === "no" ? 1 : 0.6;
      const score = confidence * Math.log(ratio);
      // Only answers that genuinely pointed at this station may be
      // called decisive: "わからない" never counts (skipped above),
      // and a tentative "たぶん" needs a much stronger signal. If
      // fewer than `limit` answers qualify, fewer are shown.
      const bar = ans === "yes" || ans === "no" ? 0.7 : 1.1;
      if (score > bar) scored.push({ entry, score });
    }
    scored.sort((a, b) => b.score - a.score);
    // Avoid near-duplicate evidence from the same exclusion group.
    const seenGroups = new Set<string>();
    const out: LoggedAnswer[] = [];
    for (const { entry } of scored) {
      const g = entry.question.group;
      if (g && seenGroups.has(g)) continue;
      if (g) seenGroups.add(g);
      out.push(entry);
      if (out.length >= limit) break;
    }
    return out;
  }

  private entropyOf(post: Float64Array): number {
    let h = 0;
    for (const p of post) if (p > 0) h -= p * Math.log(p);
    return h;
  }

  /** 0..1 progress: how concentrated the group posterior has become. */
  concentration(): number {
    const gw = this.groupPosterior(this.posterior());
    const hMax = Math.log(STATION_GROUPS.length);
    return Math.min(1, Math.max(0, 1 - this.entropyOf(gw) / hMax));
  }

  /** Posterior snapshot computed once for suspects list + map + meters. */
  view(topN = 8, pointN = 200): CandidateView {
    const post = this.posterior();
    const gw = this.groupPosterior(post);
    const groupOrder = this.sortedGroupOrder(gw);
    const h = this.entropyOf(gw);
    return {
      top: this.toCandidates(groupOrder.slice(0, topN), post, gw),
      points: this.toCandidates(groupOrder.slice(0, pointN), post, gw),
      concentration: Math.min(1, Math.max(0, 1 - h / Math.log(STATION_GROUPS.length))),
      scene: this.sceneFrom(post, this.sortedOrder(post)),
      effective: Math.max(1, Math.round(Math.exp(h))),
      informative: this.informativeCount,
    };
  }

  /**
   * Next question by exact expected information gain (mutual information
   * between the station and a yes/no answer). While the posterior is
   * diffuse the gain is computed over all stations; once the top
   * candidates cluster in roughly one area it switches to a
   * head-to-head ("duel") mode: gain is computed over the surviving
   * candidates only, concrete station facts (transfer, structure,
   * operator type) are boosted, and questions are ranked by how sharply
   * they separate the leading rivals from each other. In that endgame
   * it may also synthesize a decisive question whose threshold is tuned
   * to split the top candidates (e.g. neighbour spacing in minutes).
   * Only a whisper of category rotation remains; identification first.
   */
  pickNext(): Question | null {
    // Opening question is fixed for a natural conversation start.
    if (this.asked.length === 0) {
      const first = QUESTIONS.find((q) => q.id === "bustle");
      if (first && !this.skippedSet.has(first.id)) return first;
    }
    const w = this.posterior();
    const gw = this.groupPosterior(w);
    const effective = Math.exp(this.entropyOf(gw));
    let focus: FocusGroup[] | null = null;
    const topOrder = this.sortedOrder(w);
    const groupOrder = this.sortedGroupOrder(gw);
    const topMass = groupOrder.slice(0, 3).reduce((a, id) => a + (gw[id] ?? 0), 0);
    // Endgame head-to-head ("duel") mode: once the surviving candidates
    // sit in roughly one area, the question that best separates those
    // rivals matters more than one that splits the whole country. The
    // old trigger (effective <= 70 and top-60 holding 85% of the mass)
    // fired far too late in cities, where dozens of look-alike stations
    // share the mass: landmark questions kept winning on global gain and
    // the guess went to a neighbouring rival that a transfer/structure
    // question would have eliminated. So duel mode now starts from
    // geographic clustering of the top mass, much earlier.
    const cluster = this.clusterSpread(gw, groupOrder);
    const duelMode =
      this.informativeCount >= 8 &&
      effective <= 1500 &&
      cluster.mass >= 0.45 &&
      (cluster.rmsKm <= 70 || (this.informativeCount >= 11 && topMass >= 0.15 && cluster.rmsKm <= 110));
    if (duelMode || effective <= 70) {
      const topN = groupOrder.slice(0, duelMode ? 100 : 60);
      let mass = 0;
      for (const id of topN) mass += gw[id] ?? 0;
      if (duelMode || mass >= 0.85) {
        focus = this.focusGroups(topN, w, gw, true);
      }
    }
    const duelActive = duelMode && focus !== null;
    const rivals = this.focusGroups(groupOrder.slice(0, 8), w, gw, false);
    // Information gain about which group the station is in. In focus
    // mode a group's yes-probability is the posterior mixture over its
    // members, so a question that only tells two names for the same
    // station front apart earns no gain.
    const gainOf = (qyAt: (stationIdx: number) => number, _noise = 0.1): number => {
      let predYes = 0;
      let expectedH = 0;
      if (focus) {
        for (const f of focus) {
          let yes = 0;
          f.group.members.forEach((m, k) => {
            yes += (f.memberWeights[k] ?? 0) * qyAt(m.idx);
          });
          predYes += f.weight * yes;
          if (yes > 0 && yes < 1) expectedH += f.weight * (-yes * Math.log(yes) - (1 - yes) * Math.log(1 - yes));
        }
      } else {
        for (let i = 0; i < w.length; i++) {
          const wi = w[i] ?? 0;
          if (wi < 1e-12) continue;
          const yes = qyAt(i);
          predYes += wi * yes;
          if (yes > 0 && yes < 1) expectedH += wi * (-yes * Math.log(yes) - (1 - yes) * Math.log(1 - yes));
        }
      }
      if (predYes < 0.002 || predYes > 0.998) return -Infinity;
      return -predYes * Math.log(predYes) - (1 - predYes) * Math.log(1 - predYes) - expectedH;
    };

    // Opening phase: bonus for questions whose answer splits the map
    // into regions, fading out over the first several answers so the
    // endgame ranking is untouched.
    const regionWeight =
      !focus && this.regionBonus > 0 && this.informativeCount < 5
        ? this.regionBonus * (1 - this.informativeCount / 5)
        : 0;
    let cellMass: Float64Array | null = null;
    if (regionWeight > 0) {
      cellMass = new Float64Array(CELL_COUNT);
      for (let i = 0; i < w.length; i++) {
        const wi = w[i] ?? 0;
        if (wi < 1e-12) continue;
        const c = CELL_OF[i] ?? 0;
        cellMass[c] = (cellMass[c] ?? 0) + wi;
      }
    }
    const cellYes = regionWeight > 0 ? new Float64Array(CELL_COUNT) : null;

    let best: Question | null = null;
    let bestScore = -Infinity;
    let bestRawGain = -Infinity;
    for (let qi = 0; qi < QUESTIONS.length; qi++) {
      const q = QUESTIONS[qi];
      if (!q || this.askedSet.has(q.id) || this.skippedSet.has(q.id)) continue;
      // In duel mode a concrete station fact must not be blocked just
      // because softer questions from its group were asked earlier.
      if (
        q.group &&
        !(duelActive && q.hard) &&
        (this.groupCounts.get(q.group) ?? 0) >= (q.groupLimit ?? 1)
      ) continue;
      const qy = QY[qi];
      const hq = HQ[qi];
      if (!qy || !hq) continue;
      // Global gain over all stations, using precomputed entropies.
      let predYes = 0;
      let expectedH = 0;
      for (let i = 0; i < w.length; i++) {
        const wi = w[i] ?? 0;
        if (wi < 1e-12) continue;
        predYes += wi * (qy[i] ?? 0.5);
        expectedH += wi * (hq[i] ?? 0);
      }
      if (predYes < 0.002 || predYes > 0.998) continue;
      const globalGain =
        -predYes * Math.log(predYes) - (1 - predYes) * Math.log(1 - predYes) - expectedH;
      let score = globalGain;
      if (focus && !duelActive) {
        score = gainOf((i) => qy[i] ?? 0.5);
        if (!Number.isFinite(score)) continue;
      }
      if (score > bestRawGain) bestRawGain = score;
      if (duelActive) {
        // Blend: keep some global gain so a question that only splits
        // the current top set cannot mislead when the true station is
        // still in the tail, add the focus-set gain, and rank by how
        // sharply the question separates the leading rivals from each
        // other. Concrete station facts (transfer / structure /
        // operator) are trusted over soft scenery models whose p is a
        // rough heuristic: among neighbouring look-alikes those facts
        // are what actually differ.
        const focusGain = gainOf((i) => qy[i] ?? 0.5);
        const sep = this.rivalSeparation(qy, rivals);
        score =
          0.55 * globalGain +
          (Number.isFinite(focusGain) ? focusGain : 0) * (q.hard ? 1.25 : 1) +
          0.35 * sep * (q.hard ? 1 : 0.6);
      } else if (regionWeight > 0 && cellMass && cellYes) {
        // Region mutual information: h(predYes) - sum_cell P(cell) *
        // h(P(yes | cell)). Snow / sea direction / sunset-time style
        // questions score high; operator facts score near zero.
        cellYes.fill(0);
        for (let i = 0; i < w.length; i++) {
          const wi = w[i] ?? 0;
          if (wi < 1e-12) continue;
          const c = CELL_OF[i] ?? 0;
          cellYes[c] = (cellYes[c] ?? 0) + wi * (qy[i] ?? 0.5);
        }
        let condH = 0;
        for (let c = 0; c < CELL_COUNT; c++) {
          const pc = cellMass[c] ?? 0;
          if (pc < 1e-12) continue;
          const py = (cellYes[c] ?? 0) / pc;
          if (py > 0 && py < 1) {
            condH += pc * (-py * Math.log(py) - (1 - py) * Math.log(1 - py));
          }
        }
        const regionMI =
          -predYes * Math.log(predYes) -
          (1 - predYes) * Math.log(1 - predYes) -
          condH;
        // Region information leads, identity gain follows: with the
        // plain sum the operator/line facts (huge identity gain, tiny
        // region MI) still win every opening slot and the map stays
        // nationwide for a dozen questions.
        score = this.regionGainWeight * score + regionWeight * Math.max(0, regionMI);
        if (q.category === this.lastCategory) score *= 0.97;
      } else if (q.category === this.lastCategory) {
        score *= 0.97;
      }
      if (score > bestScore) {
        bestScore = score;
        best = q;
      }
    }

    // Endgame decider: a synthesized threshold question tuned to split
    // the top candidates, used when it beats every pool question.
    let decisive: { question: Question; gain: number } | null = null;
    if (focus && this.synthCount < 3) {
      decisive = this.decisiveQuestion(rivals, gainOf);
    }
    // Regional landmark: once the candidates sit in roughly one area,
    // ask how long that area's landmark takes ("東京タワーまで30分以内？").
    // The player usually knows this time well, so it gets a small bonus
    // over heuristic pool questions of similar modelled gain.
    const landmark = this.landmarksEnabled
      ? this.landmarkQuestion(topOrder, w, effective, gainOf)
      : null;
    // In duel mode landmark times barely differ between neighbouring
    // rivals, so they no longer get their bonus over pool questions:
    // a landmark must clearly beat the best duel question to interrupt.
    const landmarkBar = duelActive ? bestScore * 1.15 : bestScore * 1.0;
    if (
      landmark &&
      landmark.gain > landmarkBar &&
      (!decisive || landmark.gain >= decisive.gain)
    ) {
      return landmark.question;
    }
    if (
      decisive &&
      decisive.gain > bestRawGain * 1.03 &&
      !(duelActive && best?.hard)
    ) {
      return decisive.question;
    }
    if (best && (duelActive || (focus && (effective <= 60 || topMass >= 0.5)))) {
      return { ...best, decisive: true };
    }
    return best;
  }

  /** Weighted RMS spread (km) of the groups holding the top ~50% mass. */
  private clusterSpread(
    gw: Float64Array,
    groupOrder: number[],
  ): { mass: number; rmsKm: number } {
    let mass = 0;
    let latSum = 0;
    let lonSum = 0;
    const head: number[] = [];
    for (const id of groupOrder) {
      if (mass >= 0.5 || head.length >= 120) break;
      const wi = gw[id] ?? 0;
      const group = STATION_GROUPS[id];
      if (!group || wi <= 0) continue;
      head.push(id);
      mass += wi;
      latSum += wi * group.lat;
      lonSum += wi * group.lon;
    }
    if (mass <= 0 || head.length === 0) return { mass: 0, rmsKm: Infinity };
    const cLat = latSum / mass;
    const cLon = lonSum / mass;
    let varSum = 0;
    for (const id of head) {
      const group = STATION_GROUPS[id];
      if (!group) continue;
      const d = distKm(group.lat, group.lon, cLat, cLon);
      varSum += ((gw[id] ?? 0) / mass) * d * d;
    }
    return { mass, rmsKm: Math.sqrt(varSum) };
  }

  /**
   * How sharply a question separates the leading rival groups from each
   * other: posterior-weighted mean |p_i - p_j| over pairs of the top
   * candidates, where a group's p is the mixture over its members.
   * 0 = every rival answers alike, ~1 = the rivals split cleanly.
   * Members of one group are never rivals, so a question that only
   * tells two names for the same station front apart scores nothing.
   */
  private rivalSeparation(qy: Float32Array, rivals: FocusGroup[]): number {
    let mass = 0;
    for (const r of rivals) mass += r.weight;
    if (mass <= 0 || rivals.length < 2) return 0;
    const yesOf = rivals.map((r) => {
      let yes = 0;
      r.group.members.forEach((m, k) => {
        yes += (r.memberWeights[k] ?? 0) * (qy[m.idx] ?? 0.5);
      });
      return yes;
    });
    let sep = 0;
    for (let a = 0; a < rivals.length; a++) {
      for (let b = a + 1; b < rivals.length; b++) {
        sep +=
          2 *
          ((rivals[a]?.weight ?? 0) / mass) *
          ((rivals[b]?.weight ?? 0) / mass) *
          Math.abs((yesOf[a] ?? 0.5) - (yesOf[b] ?? 0.5));
      }
    }
    return sep;
  }

  /**
   * Strongest unasked concrete-fact question for separating the current
   * leading rivals, as a rivalSeparation value. Used to delay the guess
   * while a decisive head-to-head question is still available.
   */
  private bestDuelSeparation(w: Float64Array): number {
    const gw = this.groupPosterior(w);
    const rivals = this.focusGroups(this.sortedGroupOrder(gw).slice(0, 8), w, gw, false);
    let best = 0;
    for (let qi = 0; qi < QUESTIONS.length; qi++) {
      const q = QUESTIONS[qi];
      if (!q?.hard || questionNoise(q) > 0.12 || this.askedSet.has(q.id) || this.skippedSet.has(q.id)) continue;
      const qy = QY[qi];
      if (!qy) continue;
      const sep = this.rivalSeparation(qy, rivals);
      if (sep > best) best = sep;
    }
    return best;
  }

  /**
   * Synthesize a yes/no question about travel time to a landmark of the
   * area the candidates have narrowed to ("大阪城まで電車で45分以内？").
   * Only fires once the rough location is known: enough informative
   * answers, a concentrated posterior, and the top candidates clustered
   * in one region (small weighted RMS spread around their centroid), so
   * the landmark named is plausibly the player's own area. Among the
   * landmarks near that centroid, the landmark/threshold pair with the
   * highest information gain wins. At most 6 per game, at most 3
   * thresholds per landmark, and a repeat threshold must differ enough
   * from earlier ones to act as another cut rather than a repeat.
   */
  private landmarkQuestion(
    topOrder: number[],
    w: Float64Array,
    effective: number,
    gainOf: (qyAt: (stationIdx: number) => number, noise?: number) => number,
  ): { question: Question; gain: number } | null {
    const askedTotal = [...this.landmarkThresholds.values()].reduce((a, v) => a + v.length, 0);
    if (askedTotal >= 6 || this.informativeCount < 6 || effective > 2000) return null;

    // Weighted centroid + spread of the stations holding the top mass.
    let mass = 0;
    let latSum = 0;
    let lonSum = 0;
    const head: number[] = [];
    for (const i of topOrder) {
      if (mass >= 0.85 || head.length >= 250) break;
      const wi = w[i] ?? 0;
      const s = STATIONS[i];
      if (!s || wi <= 0) continue;
      head.push(i);
      mass += wi;
      latSum += wi * s.lat;
      lonSum += wi * s.lon;
    }
    if (mass < 0.55 || head.length === 0) return null;
    const cLat = latSum / mass;
    const cLon = lonSum / mass;
    let varSum = 0;
    for (const i of head) {
      const s = STATIONS[i];
      if (!s) continue;
      const d = distKm(s.lat, s.lon, cLat, cLon);
      varSum += ((w[i] ?? 0) / mass) * d * d;
    }
    const rmsKm = Math.sqrt(varSum);
    if (rmsKm > 150) return null;

    // Landmarks plausibly belonging to this area, nearest first.
    const near = LANDMARKS.map((lm) => ({ lm, d: distKm(cLat, cLon, lm.lat, lm.lon) }))
      .filter(({ lm, d }) => d <= 160 && (this.landmarkThresholds.get(lm.id)?.length ?? 0) < 3)
      .sort((a, b) => a.d - b.d)
      .slice(0, 8);
    if (near.length === 0) return null;

    const thresholds = [5, 10, 15, 20, 25, 30, 40, 50, 60, 75, 90, 120];
    let best: { question: Question; gain: number } | null = null;
    for (const { lm } of near) {
      const minutes = minutesTo(lm);
      const askedHere = this.landmarkThresholds.get(lm.id) ?? [];
      for (const t of thresholds) {
        if (askedHere.some((prev) => t / prev > 0.78 && t / prev < 1.28)) continue;
        const id = `landmark-${lm.id}-${t}`;
        if (this.askedSet.has(id) || this.skippedSet.has(id)) continue;
        // Wide sigmoid: straight-line distance is a coarse proxy for
        // real travel time, so the answer must not crush candidates.
        const scale = Math.max(6, t * 0.25);
        const pAt = (i: number) => clamp(sig((t - (minutes[i] ?? 999)) / scale), 0.04, 0.96);
        const gain = gainOf((i) => {
          const pv = pAt(i);
          return 0.88 * pv + 0.12 * (1 - pv);
        }, 0.12);
        if (!Number.isFinite(gain) || (best && gain <= best.gain)) continue;
        best = {
          gain,
          question: {
            id,
            category: "landmark",
            landmark: true,
            landmarkId: lm.id,
            landmarkThreshold: t,
            noise: 0.12,
            text: `${lm.name}まで、${lm.access}で${t}分以内で行ける？`,
            reactYes: `${lm.name}まで${t}分以内かあ。かなり絞れたよ`,
            reactNo: `${lm.name}までは${t}分じゃ着かないんだね。ふむふむ`,
            p: (s) => pAt(s.idx),
          },
        };
      }
    }
    return best;
  }

  /**
   * Synthesize a yes/no question whose threshold separates the top
   * candidates on a quantity the player can feel: minutes to the next
   * station, to the big city, to a shinkansen station, or by car to
   * the sea. Returns null when no threshold splits them cleanly.
   */
  private decisiveQuestion(
    rivals: FocusGroup[],
    gainOf: (qyAt: (stationIdx: number) => number, noise?: number) => number,
  ): { question: Question; gain: number } | null {
    const specs: Array<{
      key: string;
      category: Question["category"];
      value: (s: Station) => number;
      text: (t: number) => string;
      scale: (t: number) => number;
    }> = [
      {
        key: "spacingMin", category: "station",
        value: (s) => s.spacing * 1.6,
        text: (t) => `隣の駅まで、電車で${Math.max(1, Math.round(t))}分以上乗る？`,
        scale: (t) => Math.max(0.8, t * 0.35),
      },
      {
        key: "metroMin", category: "travel",
        value: (s) => s.bigCityKm * 1.7,
        text: (t) => `大都市の中心まで、電車で${Math.max(5, Math.round(t / 5) * 5)}分以上かかる？`,
        scale: (t) => Math.max(6, t * 0.3),
      },
      {
        key: "shinkMin", category: "travel",
        value: (s) => s.shinkKm * 1.7,
        text: (t) => `新幹線の駅まで、${Math.max(5, Math.round(t / 5) * 5)}分以上かかる？`,
        scale: (t) => Math.max(6, t * 0.3),
      },
      {
        key: "coastCarMin", category: "scenery",
        value: (s) => s.coastKm * 2.2,
        text: (t) => `海まで、車で${Math.max(5, Math.round(t / 5) * 5)}分以上かかる？`,
        scale: (t) => Math.max(6, t * 0.3),
      },
    ];
    let best: { question: Question; gain: number } | null = null;
    const topMassTotal = rivals.reduce((a, r) => a + r.weight, 0);
    if (topMassTotal <= 0) return null;
    for (const spec of specs) {
      // A group's value is the posterior mixture over its members.
      const entries = rivals
        .map((r) => {
          let v = 0;
          r.group.members.forEach((m, k) => {
            v += (r.memberWeights[k] ?? 0) * spec.value(m);
          });
          return { v, mass: r.weight / topMassTotal };
        })
        .sort((a, b) => a.v - b.v);
      if (entries.length < 2) continue;
      // Candidate thresholds: midpoints that split the top mass 25-75%.
      let cum = 0;
      for (let k = 0; k < entries.length - 1; k++) {
        cum += entries[k]?.mass ?? 0;
        const lo = entries[k]?.v ?? 0;
        const hi = entries[k + 1]?.v ?? 0;
        if (cum < 0.25 || cum > 0.75 || hi - lo < spec.scale((lo + hi) / 2) * 0.8) continue;
        const t = (lo + hi) / 2;
        const id = `decisive-${spec.key}-${Math.round(t * 10)}`;
        if (this.askedSet.has(id) || this.skippedSet.has(id)) continue;
        const scale = spec.scale(t);
        const p = (s: Station) => clamp(sig((spec.value(s) - t) / scale), 0.04, 0.96);
        const gain = gainOf((i) => {
          const s = STATIONS[i];
          const pv = s ? p(s) : 0.5;
          return 0.9 * pv + 0.1 * (1 - pv);
        }, 0.1);
        if (Number.isFinite(gain) && (!best || gain > best.gain)) {
          best = {
            gain,
            question: {
              id,
              category: spec.category,
              decisive: true,
              noise: 0.1,
              text: spec.text(t),
              reactYes: "なるほど…！候補がぐっと絞れたよ",
              reactNo: "そうか…！候補がぐっと絞れたよ",
              p,
            },
          };
        }
      }
    }
    return best;
  }

  answer(question: Question, ans: Answer): void {
    this.invalidateCache();
    const qi = Q_INDEX.get(question.id);
    this.history.push({
      logW: Float64Array.from(this.logW),
      asked: [...this.asked],
      askedSet: new Set(this.askedSet),
      groupCounts: new Map(this.groupCounts),
      lastCategory: this.lastCategory,
      guessesMade: this.guessesMade,
      questionsAtLastGuess: this.questionsAtLastGuess,
      minSinceGuess: this.minSinceGuess,
      guessedGroupIds: [...this.guessedGroupIds],
      question,
      informativeCount: this.informativeCount,
      decisiveCount: this.decisiveCount,
      synthCount: this.synthCount,
      duelCountAtLastGuess: this.duelCountAtLastGuess,
      landmarkThresholds: new Map(
        [...this.landmarkThresholds].map(([k, v]) => [k, [...v]]),
      ),
      answerLogLength: this.answerLog.length,
    });
    this.answerLog.push({ question, ans });
    // Each question carries its own reliability: a concrete station
    // fact (transfer or not, JR or not) counts almost fully, while a
    // soft impression only nudges — its modelled p is a heuristic and
    // one contradicting answer must not crush the true station.
    const baseNoise = questionNoise(question);
    const noise = Math.min(0.45, Math.max(0.01, baseNoise * this.noiseScale));
    const like = answerLikelihood(ans, noise, this.probScale);
    if (ans !== "dunno") {
      const qy = qi === undefined ? undefined : QY[qi];
      for (let i = 0; i < this.logW.length; i++) {
        const p = qy
          ? ((qy[i] ?? 0.5) - baseNoise) / (1 - 2 * baseNoise)
          : (() => {
              const s = STATIONS[i];
              return s ? question.p(s) : 0.5;
            })();
        this.logW[i] = (this.logW[i] ?? 0) + this.temper * Math.log(like(p));
      }
      this.applyAggregate(question, ans, like);
    }
    if (question.decisive) this.decisiveCount += 1;
    if (question.decisive && qi === undefined) this.synthCount += 1;
    if (question.landmark && question.landmarkId && question.landmarkThreshold) {
      const list = this.landmarkThresholds.get(question.landmarkId) ?? [];
      list.push(question.landmarkThreshold);
      this.landmarkThresholds.set(question.landmarkId, list);
    }
    if (ans !== "dunno") this.informativeCount += 1;
    this.asked.push(question.id);
    this.askedSet.add(question.id);
    if (question.group) {
      this.groupCounts.set(question.group, (this.groupCounts.get(question.group) ?? 0) + 1);
    }
    this.lastCategory = question.category;
  }

  /**
   * All-player aggregate adjustment: for station groups where past
   * players (who told us the correct station) answered this question,
   * nudge the likelihood from the model p toward the empirical
   * yes-rate, smoothed toward the model (alpha=3 pseudo-counts) and
   * capped, so a handful of plays — or a poisoned submission — can
   * only tilt, never crush. Groups without data are untouched, so
   * with no collected data the game is exactly the model-only game.
   */
  private applyAggregate(
    question: Question,
    ans: Answer,
    like: (p: number) => number,
  ): void {
    const entries = this.aggregateByQuestion.get(question.id);
    if (!entries?.length) return;
    const yesSide = ans === "yes" || ans === "probYes";
    const tentative = ans === "probYes" || ans === "probNo";
    for (const { groupId, yes, no } of entries) {
      const group = STATION_GROUPS[groupId];
      if (!group) continue;
      for (const m of group.members) {
        const p = clamp(question.p(m), 0.02, 0.98);
        const empYes = (yes + 3 * p) / (yes + no + 3);
        const empAns = yesSide ? empYes : 1 - empYes;
        const modelAns = Math.max(0.02, like(p));
        const ratio = Math.max(
          -1.2,
          Math.min(1.2, Math.log(Math.max(0.02, empAns) / modelAns)),
        );
        const weight = tentative ? 0.45 : 0.7;
        this.logW[m.idx] = (this.logW[m.idx] ?? 0) + weight * ratio;
      }
    }
  }

  /** Skip a question: it is not counted and never asked again this game. */
  skip(question: Question): void {
    this.skippedSet.add(question.id);
  }

  get canUndo(): boolean {
    return this.history.length > 0;
  }

  /**
   * Undo the most recent answer and return that question so it can be
   * re-answered. Skipped questions stay skipped.
   */
  undo(): Question | null {
    const snap = this.history.pop();
    if (!snap) return null;
    this.invalidateCache();
    this.logW = snap.logW;
    this.asked.length = 0;
    this.asked.push(...snap.asked);
    this.askedSet = snap.askedSet;
    this.groupCounts = snap.groupCounts;
    this.lastCategory = snap.lastCategory;
    this.guessesMade = snap.guessesMade;
    this.questionsAtLastGuess = snap.questionsAtLastGuess;
    this.minSinceGuess = snap.minSinceGuess;
    this.guessedGroupIds.length = 0;
    this.guessedGroupIds.push(...snap.guessedGroupIds);
    this.informativeCount = snap.informativeCount;
    this.decisiveCount = snap.decisiveCount;
    this.synthCount = snap.synthCount;
    this.duelCountAtLastGuess = snap.duelCountAtLastGuess;
    this.landmarkThresholds = snap.landmarkThresholds;
    this.answerLog.length = snap.answerLogLength;
    return snap.question;
  }

  shouldGuess(): boolean {
    if (this.guessesMade >= 3) return false;
    const sinceGuess = this.questionCount - this.questionsAtLastGuess;
    // guessEarly shifts every first-guess timing threshold earlier.
    const qc = this.questionCount + this.guessEarly;
    if (this.guessesMade === 0) {
      if (qc < 12) return false;
    } else if (sinceGuess < this.minSinceGuess) {
      return false;
    }
    const post = this.posterior();
    // Guess timing is judged on group mass: two names for the same
    // station front splitting the lead is not uncertainty.
    const gw = this.groupPosterior(post);
    let topProb = 0;
    let secondProb = 0;
    for (const v of gw) {
      if (v > topProb) {
        secondProb = topProb;
        topProb = v;
      } else if (v > secondProb) {
        secondProb = v;
      }
    }
    if (topProb >= 0.55) return true;
    // Do not announce while the leading rivals are still unseparated and
    // a concrete-fact duel question could split them: guessing between
    // neighbouring look-alikes is exactly how the wrong nearby station
    // gets announced. Keep dueling instead, up to a hard cap.
    const rivalsClose = secondProb >= 0.45 * topProb || topProb < 0.3;
    const duelLeft =
      rivalsClose && this.bestDuelSeparation(post) >= 0.15;
    if (this.guessesMade === 0) {
      if (
        rivalsClose &&
        topProb < 0.35 &&
        qc < 25 &&
        (duelLeft || this.decisiveCount < 3)
      ) {
        return false;
      }
      if (duelLeft && qc < 27 && this.decisiveCount < 9) {
        return false;
      }
      // Guessing early with a diffuse posterior wastes a guess; asking a
      // few more discriminating questions first identifies far better.
      if (topProb >= 0.45) return true;
      if (qc >= 17 && topProb >= 0.25) return true;
      if (qc >= 20 && topProb >= 0.15) return true;
      if (qc >= 23 && !duelLeft) return true;
      if (qc >= 27) return true;
    } else {
      if (
        duelLeft &&
        sinceGuess < 6 &&
        this.questionCount < 34 &&
        this.decisiveCount - this.duelCountAtLastGuess < 4
      ) {
        return false;
      }
      if (topProb >= 0.45) return true;
      if (sinceGuess >= (this.guessesMade === 1 ? 5 : 4)) return true;
    }
    if (this.questionCount >= 34) return true;
    return false;
  }

  /** Announce the leading group; any member being the player's station hits. */
  makeGuess(): StationGroup {
    const top = this.topK(1)[0];
    const group = top?.group ?? (STATION_GROUPS[0] as StationGroup);
    this.guessesMade += 1;
    this.questionsAtLastGuess = this.questionCount;
    this.duelCountAtLastGuess = this.decisiveCount;
    this.guessedGroupIds.push(group.id);
    return group;
  }

  /** Player said the guess was wrong: near = same area, far = different area. */
  guessFeedback(guessed: StationGroup, kind: GuessFeedback): void {
    this.invalidateCache();
    this.minSinceGuess = kind === "veryNear" ? 3 : 4;
    for (let i = 0; i < STATIONS.length; i++) {
      const s = STATIONS[i];
      if (!s) continue;
      if (s.groupId === guessed.id) {
        this.logW[i] = (this.logW[i] ?? 0) - 30;
        continue;
      }
      const d = Math.min(
        ...guessed.members.map((m) => distKm(s.lat, s.lon, m.lat, m.lon)),
      );
      const like =
        kind === "veryNear"
          ? 0.03 + 0.94 * Math.exp(-Math.pow(d / 3, 2))
          : kind === "near"
            ? 0.05 + 0.92 * Math.exp(-Math.pow(d / 12, 2))
            : 0.15 + 0.85 * sig((d - 20) / 25);
      this.logW[i] = (this.logW[i] ?? 0) + Math.log(like);
    }
  }

  /** Posterior-weighted scenery for the diorama. */
  scene(): SceneAttrs {
    const post = this.posterior();
    const idx = this.sortedOrder(post);
    return this.sceneFrom(post, idx);
  }

  private sceneFrom(post: Float64Array, idx: number[]): SceneAttrs {
    let sea = 0, mountain = 0, urban = 0, snow = 0, warm = 0, island = 0, wSum = 0;
    for (const i of idx.slice(0, 300)) {
      const s = STATIONS[i];
      const w = post[i] ?? 0;
      if (!s || w <= 0) continue;
      sea += w * sig((4.5 - s.coastKm) / 2.4);
      mountain += w * sig(-1.6 + s.relief / 130 + s.elev / 450);
      urban += w * s.urban;
      snow += w * s.snow;
      warm += w * s.warm;
      island += w * (s.island >= 1 ? 1 : 0);
      wSum += w;
    }
    if (wSum <= 0) return { sea: 0, mountain: 0, urban: 0.3, snow: 0, warm: 0.5, island: 0, rural: 0.7 };
    const u = urban / wSum;
    return {
      sea: sea / wSum,
      mountain: mountain / wSum,
      urban: u,
      snow: snow / wSum,
      warm: warm / wSum,
      island: island / wSum,
      rural: 1 - u,
    };
  }
}
