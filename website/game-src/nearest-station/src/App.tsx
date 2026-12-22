import { useEffect, useMemo, useRef, useState } from "react";
import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { OneScreen } from "@hatch/space-sdk/client";
import { api } from "./api";
import { Game, type Answer, type Candidate, type CandidateView, type LoggedAnswer, type SceneAttrs } from "./game/engine";
import {
  lastLearnedLabel, loadAggregateStats, loadLearnedPlays,
  refreshAggregateStats, saveLearnedPlay, submitAggregatePlay,
} from "./game/learning";
import type { Question } from "./game/questions";
import { STATIONS, STATION_COUNT, groupOf, type StationGroup } from "./game/stations";
import { Diorama } from "./components/Diorama";
import { CandidateMap } from "./components/CandidateMap";
import { SuspectsList } from "./components/Suspects";
import { playChime, playHit, playMiss, playPop, setSoundEnabled, soundEnabled } from "./game/sound";
import yorineko from "./assets/yorineko.webp";

type Phase = "title" | "asking" | "guessing" | "result" | "history";
type ViewTab = "scene" | "map" | "suspects";
type ResultKind = "hit1" | "hit" | "near" | "miss";

const NEUTRAL_SCENE: SceneAttrs = {
  sea: 0.2, mountain: 0.45, urban: 0.16, snow: 0.06, warm: 0.5, island: 0, rural: 0.84,
};

const ANSWER_BUTTONS: Array<{ ans: Answer; label: string }> = [
  { ans: "yes", label: "はい" },
  { ans: "no", label: "いいえ" },
  { ans: "probYes", label: "たぶん、はい" },
  { ans: "dunno", label: "わからない" },
  { ans: "probNo", label: "たぶん、いいえ" },
];

/**
 * Turn a yes/no question plus its answer into a plain statement for
 * the "決め手になった答え" list ("駅前にコンビニ、ある？" + はい →
 * "駅前にコンビニ、ある"). Falls back to quoting the question with
 * the answer when no confident rewrite rule matches.
 */
function answerStatement(entry: LoggedAnswer): string {
  const { question, ans } = entry;
  const yesSide = ans === "yes" || ans === "probYes";
  // Last sentence only (drops lead-ins like "まず駅前の様子を教えて。").
  let core = question.text.split("。").pop() ?? question.text;
  core = core.replace(/？$/, "").replace(/（[^）]*）$/, "").trim();
  if (yesSide) {
    if (/(感じ|駅|場所|土地|距離|編成|雰囲気|定番|形|音|タイプ)$/.test(core)) return `${core}だ`;
    return core;
  }
  const negations: Array<[RegExp, string]> = [
    [/見える$/, "見えない"],
    [/聞こえる$/, "聞こえない"],
    [/行ける$/, "行けない"],
    [/できる$/, "できない"],
    [/流れる$/, "流れない"],
    [/過ぎてる$/, "過ぎてない"],
    [/過ぎる$/, "過ぎない"],
    [/てる$/, "てない"],
    [/でる$/, "でない"],
    [/ある$/, "ない"],
    [/いる$/, "いない"],
    [/する$/, "しない"],
    [/来る$/, "来ない"],
    [/乗る$/, "乗らない"],
    [/集まる$/, "集まらない"],
    [/通る$/, "通らない"],
    [/渡る$/, "渡らない"],
    [/止まる$/, "止まらない"],
    [/いい$/, "よくない"],
    [/多い$/, "多くない"],
    [/近い$/, "近くない"],
    [/暖かい$/, "暖かくない"],
    [/明るい$/, "明るくない"],
    [/暗い$/, "暗くない"],
    [/寒い$/, "寒くない"],
    [/暑い$/, "暑くない"],
    [/大変$/, "大変ではない"],
    [/必要$/, "必要ではない"],
    [/感じ$/, "感じではない"],
  ];
  for (const [pattern, replacement] of negations) {
    if (pattern.test(core)) return core.replace(pattern, replacement);
  }
  if (/い$/.test(core)) return `${core.slice(0, -1)}くない`;
  if (/(駅|場所|土地|ターミナル|編成|雰囲気|定番|形|音|タイプ|距離)$/.test(core)) {
    return `${core}ではない`;
  }
  return `「${core}？」→ いいえ`;
}

const GUESS_COMMENTS = [
  "鼻がピクピクしてる。たぶん当たってる",
  "駅の空気、つかんだ気がする",
  "しっぽが勝手に揺れてる。自信あるよ",
  "推理ノート、びっしり埋まったよ",
];

function meterComment(c: number): string {
  if (c < 0.3) return "まだ候補は広いなあ";
  if (c < 0.55) return "だいぶ絞れてきたよ";
  if (c < 0.75) return "かなり近づいてる気がする";
  return "もう少しで分かりそう…！";
}

function StationSign({ group, big = false }: { group: StationGroup; big?: boolean }) {
  // A grouped interchange names every member; shrink the type so a
  // long combined label still fits the sign.
  const len = group.label.length;
  const size = big
    ? len <= 6 ? "text-4xl" : len <= 11 ? "text-3xl" : len <= 17 ? "text-2xl" : "text-xl"
    : len <= 6 ? "text-3xl" : len <= 11 ? "text-2xl" : "text-xl";
  return (
    <div className="sign-in w-full max-w-sm overflow-hidden rounded-2xl bg-[#fffdf6] shadow-[0_10px_30px_rgba(0,0,0,0.35)] ring-1 ring-black/10">
      <div className="flex items-center justify-between bg-[#2c5f9e] px-4 py-1.5 text-[11px] font-bold tracking-widest text-white">
        <span>{group.pref}</span>
        <span>よりねこの推理</span>
      </div>
      <div className="px-4 py-4 text-center">
        <div className={`font-maru font-black leading-tight text-[#26304a] ${size}`}>
          {group.label}駅
        </div>
        {group.label.includes("／") && (
          <p className="mt-1.5 text-xs font-bold text-[#6a7194]">
            同じ場所の駅をまとめて発表してるよ。どれでも当たり！
          </p>
        )}
      </div>
      <div className="h-2 bg-[#f0763a]" />
    </div>
  );
}

/** Shown instead of candidate names until enough answers carry evidence. */
function NotYetPanel({ informative }: { informative: number }) {
  const left = Math.max(0, 6 - informative);
  return (
    <div className="flex h-full flex-col items-center justify-center gap-3 rounded-3xl bg-[var(--surface)] px-6 py-6 text-center shadow ring-1 ring-[var(--border)]">
      <div className="flex gap-1.5" aria-hidden="true">
        {[0, 1, 2, 3, 4, 5].map((i) => (
          <span
            key={i}
            className={`h-2.5 w-2.5 rounded-full ${i < informative ? "bg-[var(--accent)]" : "bg-[var(--surface-2)] ring-1 ring-[var(--border)]"}`}
          />
        ))}
      </div>
      <p className="font-maru text-lg font-black">まだ絞れていないよ</p>
      <p className="max-w-xs text-sm leading-relaxed text-[var(--dim)]">
        候補はまだ全国に広がってる。
        {left > 0
          ? `あと${left}問くらい答えると、怪しい駅と地図が見えてくるよ。`
          : "もうすぐ候補が見えてくるよ。"}
      </p>
    </div>
  );
}

export function App() {
  const queryClient = useQueryClient();
  const [phase, setPhase] = useState<Phase>("title");
  const gameRef = useRef<Game | null>(null);
  const timerRef = useRef<number | null>(null);
  const [question, setQuestion] = useState<Question | null>(null);
  const [reaction, setReaction] = useState<string | null>(null);
  const [scene, setScene] = useState<SceneAttrs>(NEUTRAL_SCENE);
  const [count, setCount] = useState(0);
  const [concentration, setConcentration] = useState(0);
  const [guess, setGuess] = useState<StationGroup | null>(null);
  const [resultKind, setResultKind] = useState<ResultKind>("miss");
  const [candidates, setCandidates] = useState<Candidate[]>([]);
  const [correctInput, setCorrectInput] = useState("");
  const [recorded, setRecorded] = useState(false);
  const [notice, setNotice] = useState("");
  const [soundOn, setSoundOn] = useState(soundEnabled());
  const [quitConfirm, setQuitConfirm] = useState(false);
  const [viewTab, setViewTab] = useState<ViewTab>("scene");
  const [suspects, setSuspects] = useState<CandidateView | null>(null);
  const [selectedSuspect, setSelectedSuspect] = useState<number | null>(null);
  const [decisive, setDecisive] = useState<LoggedAnswer[]>([]);
  const [learnedSaved, setLearnedSaved] = useState(false);
  const learnedRef = useRef(false);
  const [lastStation, setLastStation] = useState<string | null>(() => lastLearnedLabel());
  const [carryover, setCarryover] = useState(false);

  const history = useQuery({
    queryKey: ["games"],
    queryFn: () => api.listGames({ limit: 30 }),
  });

  const record = useMutation({
    mutationFn: (args: {
      questions: number;
      guesses: number;
      result: ResultKind | "quit";
      guessedStation: string;
      correctStation: string | null;
    }) => api.recordGame(args),
    onSuccess: () => queryClient.invalidateQueries({ queryKey: ["games"] }),
    onError: () => setNotice("記録の保存に失敗しちゃった。ゲーム自体は続けられるよ。"),
  });

  useEffect(() => {
    // Anonymous all-player counts for the inference tilt; silent
    // failure leaves the model-only game.
    refreshAggregateStats();
    return () => {
      if (timerRef.current) window.clearTimeout(timerRef.current);
    };
  }, []);

  const suggestions = useMemo(() => {
    const q = correctInput.trim();
    if (!q) return [];
    // One suggestion per station group, however many member names match.
    const seen = new Set<number>();
    const out: StationGroup[] = [];
    for (const s of STATIONS) {
      if (!s.name.includes(q) || seen.has(s.groupId)) continue;
      seen.add(s.groupId);
      out.push(groupOf(s));
      if (out.length >= 8) break;
    }
    return out;
  }, [correctInput]);

  function later(fn: () => void, ms: number) {
    if (timerRef.current) window.clearTimeout(timerRef.current);
    timerRef.current = window.setTimeout(fn, ms);
  }

  function refreshMeters(game: Game) {
    const view = game.view();
    setCount(game.questionCount);
    setConcentration(view.concentration);
    setScene(view.scene);
    setSuspects(view);
    setSelectedSuspect(null);
  }

  function startGame() {
    const learned = loadLearnedPlays();
    const game = new Game({ learned, aggregate: loadAggregateStats() });
    gameRef.current = game;
    setGuess(null);
    setCandidates([]);
    setCorrectInput("");
    setRecorded(false);
    setDecisive([]);
    setLearnedSaved(false);
    learnedRef.current = false;
    setCarryover(learned.length > 0);
    setLastStation(lastLearnedLabel());
    setNotice("");
    setQuitConfirm(false);
    setReaction(null);
    refreshMeters(game);
    setQuestion(game.pickNext());
    setPhase("asking");
  }

  function doGuess(game: Game) {
    const station = game.makeGuess();
    setGuess(station);
    setReaction(null);
    setPhase("guessing");
    playChime();
  }

  function nextStep(game: Game) {
    if (game.shouldGuess()) {
      doGuess(game);
      return;
    }
    const q = game.pickNext();
    if (!q) {
      doGuess(game);
      return;
    }
    setReaction(null);
    setQuestion(q);
  }

  function onAnswer(ans: Answer) {
    const game = gameRef.current;
    if (!game || !question || reaction) return;
    playPop();
    game.answer(question, ans);
    refreshMeters(game);
    setReaction(
      ans === "yes" || ans === "probYes"
        ? question.reactYes
        : ans === "dunno"
          ? "わからないかあ。大丈夫、別の手がかりを探すよ"
          : question.reactNo,
    );
    later(() => nextStep(game), 1050);
  }

  function onBack() {
    const game = gameRef.current;
    if (!game || !game.canUndo) return;
    if (timerRef.current) window.clearTimeout(timerRef.current);
    const q = game.undo();
    if (!q) return;
    playPop();
    setQuitConfirm(false);
    setReaction(null);
    setQuestion(q);
    setPhase("asking");
    refreshMeters(game);
  }

  function onSkip() {
    const game = gameRef.current;
    if (!game || !question || reaction) return;
    playPop();
    game.skip(question);
    const q = game.pickNext();
    if (!q) {
      doGuess(game);
      return;
    }
    setQuestion(q);
  }

  function finishRecord(kind: ResultKind | "quit", correctStation: string | null) {
    const game = gameRef.current;
    if (!game || recorded) return;
    setRecorded(true);
    record.mutate({
      questions: game.questionCount,
      guesses: game.guessesMade,
      result: kind,
      guessedStation: guess?.label ?? "",
      correctStation,
    });
  }

  /**
   * Remember this play (answers + correct station) so the next game
   * starts a little smarter: device-local history, plus anonymous
   * aggregate counting shared by all players.
   */
  function learnFrom(group: StationGroup) {
    const game = gameRef.current;
    if (!game || learnedRef.current) return;
    learnedRef.current = true;
    const answers = game.answerLog
      .filter(({ question }) => !question.landmark && !question.id.startsWith("decisive-"))
      .map(({ question, ans }) => ({ id: question.id, ans }));
    saveLearnedPlay({
      groupId: group.id,
      label: group.label,
      answers,
      at: new Date().toISOString(),
    });
    // Anonymous aggregate counting (answers + station group only,
    // kept server-side as totals; see learning.ts).
    submitAggregatePlay(group.id, answers);
    setLearnedSaved(true);
    setLastStation(group.label);
  }

  function onGuessHit() {
    const game = gameRef.current;
    if (!game || !guess) return;
    const kind: ResultKind = game.guessesMade <= 1 ? "hit1" : "hit";
    setResultKind(kind);
    setDecisive(game.decisiveAnswers(guess));
    setPhase("result");
    playHit();
    finishRecord(kind, guess.label);
    learnFrom(guess);
  }

  function onGuessWrong(kind: "veryNear" | "near" | "far") {
    const game = gameRef.current;
    if (!game || !guess) return;
    playMiss();
    game.guessFeedback(guess, kind);
    refreshMeters(game);
    if (game.guessesMade >= 3 || game.questionCount >= 34) {
      setCandidates(game.topK(5));
      setResultKind("miss");
      setPhase("result");
      return;
    }
    setPhase("asking");
    setQuestion(null);
    setReaction(
      kind === "veryNear"
        ? "隣くらい近いのか…！もう少しだけ聞かせて、決めるよ"
        : kind === "near"
          ? "近いのか…！そのあたりだね。もう少しだけ聞かせて"
          : "ぜんぜん違うかあ…。仕切り直して、もう少し聞かせて",
    );
    later(() => nextStep(game), 1250);
  }

  function onPickCandidate(candidate: Candidate) {
    const game = gameRef.current;
    setResultKind("near");
    if (game) setDecisive(game.decisiveAnswers(candidate.group));
    finishRecord("near", candidate.group.label);
    learnFrom(candidate.group);
    setCandidates([]);
  }

  function onTellCorrect(group: StationGroup) {
    const game = gameRef.current;
    const inCandidates = candidates.some((c) => c.group.id === group.id);
    const kind: ResultKind = inCandidates ? "near" : "miss";
    setResultKind(kind);
    if (game) setDecisive(game.decisiveAnswers(group));
    setCorrectInput("");
    finishRecord(kind, group.label);
    learnFrom(group);
    setCandidates([]);
  }

  function onSkipCorrect() {
    // The guess was wrong and the player keeps the answer: there is
    // no "decisive answer" to show for a station we never found.
    setDecisive([]);
    finishRecord("miss", null);
    setCandidates([]);
  }

  function onQuit() {
    const game = gameRef.current;
    if (game && game.questionCount >= 3) finishRecord("quit", null);
    setQuitConfirm(false);
    setPhase("title");
  }

  function toggleSound() {
    const next = !soundOn;
    setSoundOn(next);
    setSoundEnabled(next);
    if (next) playPop();
  }

  const stats = history.data?.stats;
  // Candidate names stay hidden until enough answers carry evidence;
  // before that the "top suspect" is just the prior, not a deduction.
  const informative = suspects?.informative ?? 0;
  const showSuspects = informative >= 6;
  const soundButton = (
    <button
      type="button"
      onClick={toggleSound}
      aria-label={soundOn ? "音を消す" : "音を出す"}
      className="rounded-full bg-[var(--surface)] px-3 py-1.5 text-sm font-bold text-[var(--text)] ring-1 ring-[var(--border)]"
    >
      {soundOn ? "♪ 音あり" : "音なし"}
    </button>
  );

  // ---------- title ----------
  if (phase === "title") {
    return (
      <OneScreen className="bg-[var(--bg)] text-[var(--text)]">
        <div className="flex items-center justify-between px-4 pt-3">
          <span className="text-sm font-bold text-[var(--dim)]">全国{STATION_COUNT.toLocaleString()}駅から当てるよ</span>
          {soundButton}
        </div>
        <OneScreen.Fill scroll>
          <div className="mx-auto flex w-full max-w-xl flex-col items-center gap-4 px-4 pb-4 pt-2">
            <img
              src={yorineko}
              alt="駅員の制帽をかぶった三毛猫のよりねこが、夕暮れのホームで案内しているイラスト"
              className="w-full max-w-md rounded-3xl shadow-lg ring-1 ring-black/10"
            />
            <div className="relative w-full max-w-md rounded-3xl bg-[var(--surface)] px-5 py-4 shadow ring-1 ring-[var(--border)]">
              <p className="font-maru text-base font-bold leading-relaxed">
                こんにちは、駅員見習いの「よりねこ」だよ。
                都道府県も路線も聞かないから、駅の空気を教えて。
                海の匂いとか、朝の混み具合とか…それで最寄駅を当ててみせる！
                {lastStation && (
                  <>
                    <br />
                    前は{lastStation}駅だったね。まだその近くかな？
                  </>
                )}
              </p>
            </div>
            <button
              type="button"
              onClick={startGame}
              className="font-maru w-full max-w-md rounded-full bg-[var(--accent)] px-6 py-4 text-xl font-black text-[var(--on-accent)] shadow-lg active:scale-[0.98]"
            >
              当ててみて！
            </button>
            <ul className="w-full max-w-md space-y-0.5 px-2 text-center text-xs leading-relaxed text-[var(--dim)]">
              <li>位置情報は使いません</li>
              <li>正解が分かったときだけ、答えと駅名を匿名で数えて、みんなの推理に使います（個人が分かる情報は送りません）</li>
              <li>プレイの記録はこの端末の中だけに保存します</li>
              <li>急に驚かせる演出はありません</li>
            </ul>
            <div className="w-full max-w-md rounded-3xl bg-[var(--surface)] px-5 py-4 text-sm leading-relaxed ring-1 ring-[var(--border)]">
              <p className="font-maru mb-1 font-bold">遊び方</p>
              <p>
                あなたの最寄駅を思い浮かべて、質問に「はい／いいえ」で答えてね。
                風景や暮らし、音や匂いに加えて、路線の本数やJRかどうかみたいな
                具体的なことも聞いて推理するよ。候補が絞れるまで聞いてから
                駅名を発表するから、当たってるか教えてね。自信がないときは
                「たぶん、はい／いいえ」を選ぶと、その答えの重みが軽くなるよ。
                大体の位置が絞れてきたら、近くの有名な場所まで
                「◯分以内で行ける？」みたいな質問もするよ。
                終盤は残った候補同士の違いを分ける質問を優先して、
                乗り換えできるか、地下か高架かみたいな具体的な違いを聞くよ。
                候補を分け切れていない間は、発表を遅らせて聞き続けるよ。
                会社が違っても同じ場所にある乗り換え駅同士は、ひとまとめにして
                名前を並べて発表するから、どれが最寄駅でも当たりだよ。
                答え間違えたら「戻る」で答え直せるし、
                答えにくい質問は「スキップ」できるよ。質問画面の上では
                上のバーと「のこり約○駅」で、候補が減っていく様子が見えるよ。
                数問答えると「地図」と「怪しい駅」も見られるようになるよ。
                外れて降参したら、正解を教えてもらえると嬉しいな。
                答えと駅名はこの端末に覚えるほか、匿名で数えてみんなの推理にも使うよ。
                結果画面では「決め手になった答え」も見せるね。
              </p>
            </div>
            {stats && stats.plays > 0 && (
              <button
                type="button"
                onClick={() => setPhase("history")}
                className="w-full max-w-md rounded-full bg-[var(--surface)] px-6 py-3 font-bold ring-1 ring-[var(--border)]"
              >
                これまでの記録（{stats.plays}回プレイ・一発的中{stats.hit1}回）
              </button>
            )}
            {notice && <p role="status" className="text-sm text-[var(--dim)]">{notice}</p>}
          </div>
        </OneScreen.Fill>
      </OneScreen>
    );
  }

  // ---------- history ----------
  if (phase === "history") {
    const games = history.data?.games ?? [];
    const label: Record<string, string> = {
      hit1: "一発的中", hit: "的中", near: "候補入り", miss: "外れ", quit: "途中終了",
    };
    return (
      <OneScreen className="bg-[var(--bg)] text-[var(--text)]">
        <div className="flex items-center justify-between px-4 pt-3">
          <button
            type="button"
            onClick={() => setPhase("title")}
            className="rounded-full bg-[var(--surface)] px-4 py-1.5 font-bold ring-1 ring-[var(--border)]"
          >
            ← 戻る
          </button>
          {soundButton}
        </div>
        <OneScreen.Fill scroll>
          <div className="mx-auto w-full max-w-xl px-4 pb-6 pt-3">
            <h2 className="font-maru mb-3 text-xl font-black">これまでの記録</h2>
            {stats && (
              <div className="mb-4 grid grid-cols-3 gap-2 text-center">
                <div className="rounded-2xl bg-[var(--surface)] px-2 py-3 ring-1 ring-[var(--border)]">
                  <div className="font-maru text-2xl font-black">{stats.plays}</div>
                  <div className="text-xs text-[var(--dim)]">プレイ</div>
                </div>
                <div className="rounded-2xl bg-[var(--surface)] px-2 py-3 ring-1 ring-[var(--border)]">
                  <div className="font-maru text-2xl font-black">{stats.hit1}</div>
                  <div className="text-xs text-[var(--dim)]">一発的中</div>
                </div>
                <div className="rounded-2xl bg-[var(--surface)] px-2 py-3 ring-1 ring-[var(--border)]">
                  <div className="font-maru text-2xl font-black">{stats.avgQuestions ?? "—"}</div>
                  <div className="text-xs text-[var(--dim)]">平均質問数</div>
                </div>
              </div>
            )}
            {history.isPending && <p className="text-sm text-[var(--dim)]">読み込み中…</p>}
            {history.isError && <p className="text-sm text-[var(--dim)]">記録を読み込めなかったよ。</p>}
            <ul className="flex flex-col gap-2">
              {games.map((g) => (
                <li key={g.id} className="rounded-2xl bg-[var(--surface)] px-4 py-3 ring-1 ring-[var(--border)]">
                  <div className="flex items-baseline justify-between gap-2">
                    <span className="font-maru font-black">
                      {g.correctStation ? `${g.correctStation}駅` : g.guessedStation ? `${g.guessedStation}駅` : "—"}
                    </span>
                    <span className="shrink-0 rounded-full bg-[var(--surface-2)] px-2.5 py-0.5 text-xs font-bold">
                      {label[g.result] ?? g.result}
                    </span>
                  </div>
                  <div className="mt-0.5 text-xs text-[var(--dim)]">
                    {new Date(g.createdAt).toLocaleString("ja-JP", { month: "numeric", day: "numeric", hour: "2-digit", minute: "2-digit" })}
                    {" ・ "}{g.questions}問{" ・ "}発表{g.guesses}回
                    {g.correctStation && g.guessedStation && g.correctStation !== g.guessedStation
                      ? ` ・ よりねこの発表は${g.guessedStation}駅`
                      : ""}
                  </div>
                </li>
              ))}
            </ul>
            {games.length === 0 && !history.isPending && (
              <p className="text-sm text-[var(--dim)]">まだ記録がないよ。1回遊んでみてね。</p>
            )}
          </div>
        </OneScreen.Fill>
      </OneScreen>
    );
  }

  // ---------- guessing ----------
  if (phase === "guessing" && guess) {
    return (
      <OneScreen className="bg-[var(--bg)] text-[var(--text)]">
        <div className="flex items-center justify-between px-4 pt-3">
          <span className="text-sm font-bold text-[var(--dim)]">{count}問聞いたよ</span>
          {soundButton}
        </div>
        <OneScreen.Fill>
          <div className="mx-auto flex h-full w-full max-w-xl flex-col items-center justify-center gap-4 px-4">
            <div className="flex items-end gap-3">
              <div className="cat-bob h-20 w-20 shrink-0 overflow-hidden rounded-full ring-2 ring-[var(--amber)]">
                <img src={yorineko} alt="よりねこ" className="h-full w-full origin-[47%_32%] scale-[2.1] object-cover" />
              </div>
              <div className="bubble-in relative max-w-xs rounded-3xl rounded-bl-md bg-[var(--surface)] px-4 py-3 shadow ring-1 ring-[var(--border)]">
                <p className="font-maru font-bold leading-relaxed">
                  わかった気がする…！{GUESS_COMMENTS[count % GUESS_COMMENTS.length]}。
                  あなたの最寄駅は、ここだね？
                </p>
              </div>
            </div>
            <StationSign group={guess} big />
          </div>
        </OneScreen.Fill>
        <div className="mx-auto flex w-full max-w-xl flex-col gap-2 px-4 pb-4">
          <button
            type="button"
            onClick={onGuessHit}
            className="font-maru rounded-full bg-[var(--accent)] px-6 py-4 text-xl font-black text-[var(--on-accent)] shadow-lg active:scale-[0.98]"
          >
            当たり！
          </button>
          <div className="grid grid-cols-3 gap-2">
            <button
              type="button"
              onClick={() => onGuessWrong("veryNear")}
              className="font-maru rounded-full bg-[var(--surface)] px-2 py-3 text-sm font-black ring-1 ring-[var(--border)] active:scale-[0.98]"
            >
              隣くらい近い
            </button>
            <button
              type="button"
              onClick={() => onGuessWrong("near")}
              className="font-maru rounded-full bg-[var(--surface)] px-2 py-3 text-sm font-black ring-1 ring-[var(--border)] active:scale-[0.98]"
            >
              近いけど違う
            </button>
            <button
              type="button"
              onClick={() => onGuessWrong("far")}
              className="font-maru rounded-full bg-[var(--surface)] px-2 py-3 text-sm font-black ring-1 ring-[var(--border)] active:scale-[0.98]"
            >
              ぜんぜん違う
            </button>
          </div>
          <button
            type="button"
            disabled={count === 0}
            onClick={onBack}
            aria-label="質問に戻って答え直す"
            className="font-maru rounded-full px-2 py-2 text-sm font-black text-[var(--dim)] active:scale-[0.98] disabled:opacity-40"
          >
            ← 質問に戻って答え直す
          </button>
        </div>
      </OneScreen>
    );
  }

  // ---------- result ----------
  if (phase === "result") {
    const hit = resultKind === "hit1" || resultKind === "hit";
    const shareText = hit
      ? `${count}問で最寄り駅を当てられた🚉\nhttps://blayce.f5.si/ja/game-lab/nearest-station/?v=2\n#最寄駅当てゲーム`
      : `${count}問聞かれても当てられなかった🚉\nhttps://blayce.f5.si/ja/game-lab/nearest-station/?v=2\n#最寄駅当てゲーム`;
    const shareUrl = `https://twitter.com/intent/tweet?text=${encodeURIComponent(shareText)}`;
    return (
      <OneScreen className="bg-[var(--bg)] text-[var(--text)]">
        <div className="flex items-center justify-between px-4 pt-3">
          <span className="text-sm font-bold text-[var(--dim)]">{count}問で発表</span>
          {soundButton}
        </div>
        <OneScreen.Fill scroll>
          <div className="mx-auto flex w-full max-w-xl flex-col items-center gap-4 px-4 pb-4 pt-2">
            <div className={`${hit ? "cat-bob" : ""} h-28 w-28 shrink-0 overflow-hidden rounded-full ring-2 ring-[var(--amber)]`}>
              <img src={yorineko} alt="よりねこ" className="h-full w-full origin-[47%_32%] scale-[1.9] object-cover" />
            </div>
            <div className="bubble-in w-full max-w-md rounded-3xl bg-[var(--surface)] px-5 py-4 text-center shadow ring-1 ring-[var(--border)]">
              <p className="font-maru text-lg font-black leading-relaxed">
                {resultKind === "hit1" && `一発的中！${count}問で当てちゃった。駅の空気、ちゃんと伝わってたよ`}
                {resultKind === "hit" && `やった、当たった！${count}問かかったけど、たどり着けたね`}
                {resultKind === "near" && "惜しかった…！候補の中にあったんだね。次は一発で当てるよ"}
                {resultKind === "miss" && candidates.length > 0 && `${count}問聞いても当てられなかった…降参です。この中に、あなたの駅はある？`}
                {resultKind === "miss" && candidates.length === 0 && (learnedSaved ? "教えてくれてありがとう。覚えたよ、次こそ当ててみせる" : "うーん、外れちゃった…。次こそ当ててみせるよ")}
              </p>
            </div>

            {hit && guess && <StationSign group={guess} />}

            {decisive.some((entry) => entry.ans !== "dunno") && (
              <div className="w-full max-w-md rounded-3xl bg-[var(--surface)] px-5 py-4 shadow ring-1 ring-[var(--border)]">
                <p className="font-maru mb-2 text-sm font-black text-[var(--dim)]">
                  {hit ? "決め手になった答え" : "答えからわかったこと"}
                </p>
                <ul className="space-y-1.5">
                  {decisive.filter((entry) => entry.ans !== "dunno").map((entry) => (
                    <li key={entry.question.id} className="flex items-start gap-2 text-sm font-bold leading-relaxed">
                      <span aria-hidden="true" className="mt-0.5 shrink-0 text-[var(--accent)]">●</span>
                      <span>
                        {answerStatement(entry)}
                        {(entry.ans === "probYes" || entry.ans === "probNo") && (
                          <span className="ml-1 text-xs font-bold text-[var(--dim)]">（たぶん）</span>
                        )}
                      </span>
                    </li>
                  ))}
                </ul>
                <p className="mt-3 text-xs leading-relaxed text-[var(--dim)]">
                  {hit
                    ? `答えからわかったこと：いまは${new Date().getHours()}時${String(new Date().getMinutes()).padStart(2, "0")}分。${count}問でここまでたどり着いたよ。`
                    : `いまは${new Date().getHours()}時${String(new Date().getMinutes()).padStart(2, "0")}分。${count}問聞いて、ここまでは分かったよ。`}
                  {learnedSaved && "この答えと駅名は、この端末に覚えて、匿名の集計にも数えておくね。"}
                </p>
              </div>
            )}

            {!hit && candidates.length > 0 && (
              <div className="flex w-full max-w-md flex-col gap-2">
                {candidates.map((candidate) => (
                  <button
                    key={candidate.group.id}
                    type="button"
                    onClick={() => onPickCandidate(candidate)}
                    className="font-maru flex items-center justify-between gap-2 rounded-2xl bg-[var(--surface)] px-4 py-3 text-left font-black ring-1 ring-[var(--border)] active:scale-[0.99]"
                  >
                    <span className="min-w-0">{candidate.group.label}駅</span>
                    <span className="shrink-0 text-xs font-bold text-[var(--dim)]">{candidate.group.pref}</span>
                  </button>
                ))}
                <div className="mt-2 rounded-3xl bg-[var(--surface)] px-4 py-3 ring-1 ring-[var(--border)]">
                  <label htmlFor="correct-station" className="font-maru mb-1 block text-sm font-bold">
                    ない場合は、正解を教えて
                  </label>
                  <p className="mb-2 text-xs leading-relaxed text-[var(--dim)]">
                    教えてもらった答えと駅名は、この端末に保存して次回の推理に使うほか、匿名で数えてみんなの推理にも使います。個人が分かる情報は送りません。
                  </p>
                  <input
                    id="correct-station"
                    aria-label="正解の駅名"
                    value={correctInput}
                    onChange={(e) => setCorrectInput(e.target.value)}
                    placeholder="駅名を入力"
                    className="w-full rounded-full bg-[var(--surface-2)] px-4 py-2.5 text-base outline-none ring-1 ring-[var(--border)]"
                  />
                  {suggestions.length > 0 && (
                    <ul className="mt-2 flex flex-col">
                      {suggestions.map((g) => (
                        <li key={g.id}>
                          <button
                            type="button"
                            onClick={() => onTellCorrect(g)}
                            className="flex w-full items-center justify-between gap-2 rounded-xl px-3 py-2 text-left font-bold hover:bg-[var(--surface-2)]"
                          >
                            <span className="min-w-0">{g.label}駅</span>
                            <span className="shrink-0 text-xs text-[var(--dim)]">{g.pref}</span>
                          </button>
                        </li>
                      ))}
                    </ul>
                  )}
                  <button
                    type="button"
                    onClick={onSkipCorrect}
                    className="mt-2 w-full rounded-full px-4 py-2 text-sm font-bold text-[var(--dim)]"
                  >
                    教えないで終わる
                  </button>
                </div>
              </div>
            )}
            {notice && <p role="status" className="text-sm text-[var(--dim)]">{notice}</p>}
          </div>
        </OneScreen.Fill>
        <div className="mx-auto flex w-full max-w-xl flex-col gap-2 px-4 pb-4">
          <button
            type="button"
            onClick={() => {
              if (!recorded) finishRecord(resultKind, null);
              startGame();
            }}
            className="font-maru rounded-full bg-[var(--accent)] px-6 py-4 text-lg font-black text-[var(--on-accent)] shadow-lg active:scale-[0.98]"
          >
            もう一回あそぶ
          </button>
          <div className="flex gap-2">
            <a
              href={shareUrl}
              target="_blank"
              rel="noopener noreferrer"
              aria-label="結果をXでシェアする"
              className="font-maru flex flex-1 items-center justify-center rounded-full bg-[var(--surface)] px-6 py-3.5 font-black ring-1 ring-[var(--border)] active:scale-[0.98]"
            >
              結果をシェア
            </a>
            <button
              type="button"
              onClick={() => {
                if (!recorded) finishRecord(resultKind, null);
                setPhase("title");
              }}
              className="flex-1 rounded-full bg-[var(--surface)] px-6 py-3.5 font-bold ring-1 ring-[var(--border)] active:scale-[0.98]"
            >
              タイトルへ
            </button>
          </div>
        </div>
      </OneScreen>
    );
  }

  // ---------- asking ----------
  return (
    <OneScreen className="bg-[var(--bg)] text-[var(--text)]">
      <div className="mx-auto flex w-full max-w-xl items-center justify-between gap-2 px-4 pt-3">
        <span className="font-maru shrink-0 font-black">{count + (question ? 1 : 0)}問目</span>
        <div
          className="flex min-w-0 flex-1 items-center gap-2"
          aria-label={
            suspects
              ? `候補はのこり約${suspects.effective.toLocaleString()}駅、絞り込み度 ${Math.round(concentration * 100)}パーセント`
              : `絞り込み度 ${Math.round(concentration * 100)}パーセント`
          }
        >
          <div className="h-2.5 min-w-0 flex-1 overflow-hidden rounded-full bg-[var(--surface-2)] ring-1 ring-[var(--border)]">
            <div
              className="h-full rounded-full bg-[var(--accent)] transition-all duration-700"
              style={{ width: `${Math.max(3, concentration * 100)}%` }}
            />
          </div>
          {suspects && (
            <span className="font-maru shrink-0 whitespace-nowrap text-xs font-black tabular-nums text-[var(--dim)]">
              のこり約{suspects.effective.toLocaleString()}駅
            </span>
          )}
          <span className="hidden shrink-0 text-xs font-bold text-[var(--dim)] lg:block">{meterComment(concentration)}</span>
        </div>
        {soundButton}
        <button
          type="button"
          onClick={() => setQuitConfirm(true)}
          className="shrink-0 rounded-full bg-[var(--surface)] px-3 py-1.5 text-sm font-bold text-[var(--dim)] ring-1 ring-[var(--border)]"
        >
          やめる
        </button>
      </div>

      {carryover && count === 0 && lastStation && (
        <p className="mx-auto w-full max-w-xl px-4 pt-1.5 text-center text-xs font-bold text-[var(--dim)]">
          まだ{lastStation}駅の近くかな？違っても、普通に答えてくれれば大丈夫だよ
        </p>
      )}

      <OneScreen.Fill>
        <div className="mx-auto flex h-full w-full max-w-xl flex-col gap-2.5 px-4 pt-3">
          <div className="grid grid-cols-3 gap-1 rounded-full bg-[var(--surface-2)] p-1 ring-1 ring-[var(--border)]" role="tablist" aria-label="推理の見え方">
            {(
              [
                ["scene", "風景"],
                ["map", "地図"],
                ["suspects", "怪しい駅"],
              ] as Array<[ViewTab, string]>
            ).map(([tab, label]) => (
              <button
                key={tab}
                type="button"
                role="tab"
                aria-selected={viewTab === tab}
                onClick={() => setViewTab(tab)}
                className={`font-maru rounded-full px-2 py-1.5 text-sm font-black active:scale-[0.98] ${
                  viewTab === tab
                    ? "bg-[var(--accent)] text-[var(--on-accent)] shadow"
                    : "text-[var(--dim)]"
                }`}
              >
                {label}
              </button>
            ))}
          </div>
          <div className="min-h-0 flex-1">
            {viewTab === "scene" && (
              <div className="h-full overflow-hidden rounded-3xl shadow ring-1 ring-black/10">
                <Diorama scene={scene} />
              </div>
            )}
            {viewTab === "map" && !showSuspects && <NotYetPanel informative={informative} />}
            {viewTab === "map" && showSuspects && suspects && (
              <CandidateMap
                top={suspects.top}
                points={suspects.points}
                effective={suspects.effective}
                selected={selectedSuspect}
                onSelect={setSelectedSuspect}
              />
            )}
            {viewTab === "suspects" && !showSuspects && <NotYetPanel informative={informative} />}
            {viewTab === "suspects" && showSuspects && suspects && (
              <SuspectsList
                top={suspects.top}
                effective={suspects.effective}
                selected={selectedSuspect}
                onSelect={(i) => {
                  setSelectedSuspect(i);
                  setViewTab("map");
                }}
              />
            )}
          </div>
          {!showSuspects && (
            <div className="flex items-center gap-2 rounded-full bg-[var(--surface)] py-1.5 pl-3 pr-2 shadow ring-1 ring-[var(--border)]">
              <span className="font-maru shrink-0 text-xs font-black text-[var(--dim)]">怪しい駅は</span>
              <span className="font-maru min-w-0 flex-1 truncate text-sm font-black text-[var(--dim)]">
                まだ絞れていないよ（あと{Math.max(0, 6 - informative)}問）
              </span>
            </div>
          )}
          {showSuspects && suspects && suspects.top.length > 0 && (
            <button
              type="button"
              onClick={() => setViewTab("suspects")}
              aria-label="今現在怪しい駅の上位を見る"
              className="flex items-center gap-2 rounded-full bg-[var(--surface)] py-1.5 pl-3 pr-2 text-left shadow ring-1 ring-[var(--border)] active:scale-[0.99]"
            >
              <span className="font-maru shrink-0 text-xs font-black text-[var(--dim)]">怪しいのは</span>
              <span className="flex min-w-0 flex-1 items-center gap-3 overflow-hidden">
                {suspects.top.slice(0, 3).map(({ group }, i) => (
                  <span
                    key={group.id}
                    className={`font-maru min-w-0 truncate text-sm font-black ${i === 0 ? "text-[var(--accent)]" : ""}`}
                  >
                    {i + 1}.{group.label}
                  </span>
                ))}
              </span>
              <span className="shrink-0 text-xs font-black text-[var(--dim)]">›</span>
            </button>
          )}
          <div className="flex items-end gap-3 pb-1">
            <div className={`${reaction ? "cat-think" : "cat-bob"} h-16 w-16 shrink-0 overflow-hidden rounded-full ring-2 ring-[var(--amber)]`}>
              <img src={yorineko} alt="よりねこ" className="h-full w-full origin-[47%_32%] scale-[2.1] object-cover" />
            </div>
            <div
              key={reaction ?? question?.id ?? "wait"}
              className="bubble-in relative min-h-16 flex-1 rounded-3xl rounded-bl-md bg-[var(--surface)] px-4 py-3 shadow ring-1 ring-[var(--border)]"
            >
              <p className="font-maru text-base font-bold leading-relaxed sm:text-lg">
                {reaction ?? question?.text ?? "考え中…"}
              </p>
            </div>
          </div>
        </div>
      </OneScreen.Fill>

      <div className="mx-auto w-full max-w-xl px-4 pb-4">
        {quitConfirm ? (
          <div className="flex flex-col gap-2 rounded-3xl bg-[var(--surface)] px-4 py-3 ring-1 ring-[var(--border)]">
            <p className="font-maru text-center font-bold">ここで終わりにする？</p>
            <div className="grid grid-cols-2 gap-2">
              <button
                type="button"
                onClick={onQuit}
                className="font-maru rounded-full bg-[var(--accent)] px-4 py-3 font-black text-[var(--on-accent)]"
              >
                終わる
              </button>
              <button
                type="button"
                onClick={() => setQuitConfirm(false)}
                className="font-maru rounded-full bg-[var(--surface-2)] px-4 py-3 font-black"
              >
                続ける
              </button>
            </div>
          </div>
        ) : (
          <div className="flex flex-col gap-2">
            <div className="grid grid-cols-2 gap-2">
              {ANSWER_BUTTONS.slice(0, 2).map(({ ans, label }) => (
                <button
                  key={ans}
                  type="button"
                  disabled={!question || !!reaction}
                  onClick={() => onAnswer(ans)}
                  className={`font-maru rounded-full px-4 py-4 text-lg font-black shadow active:scale-[0.98] disabled:opacity-50 ${
                    ans === "yes"
                      ? "bg-[var(--accent)] text-[var(--on-accent)]"
                      : "bg-[var(--surface)] ring-1 ring-[var(--border)]"
                  }`}
                >
                  {label}
                </button>
              ))}
            </div>
            <div className="grid grid-cols-3 gap-2">
              {ANSWER_BUTTONS.slice(2).map(({ ans, label }) => (
                <button
                  key={ans}
                  type="button"
                  disabled={!question || !!reaction}
                  onClick={() => onAnswer(ans)}
                  className="font-maru rounded-full bg-[var(--surface)] px-2 py-2.5 text-sm font-black ring-1 ring-[var(--border)] active:scale-[0.98] disabled:opacity-50"
                >
                  {label}
                </button>
              ))}
            </div>
            <div className="grid grid-cols-2 gap-2">
              <button
                type="button"
                disabled={count === 0}
                onClick={onBack}
                aria-label="前の質問に戻って答え直す"
                className="font-maru rounded-full px-2 py-2 text-sm font-black text-[var(--dim)] active:scale-[0.98] disabled:opacity-40"
              >
                ← 戻る
              </button>
              <button
                type="button"
                disabled={!question || !!reaction}
                onClick={onSkip}
                aria-label="この質問をスキップする"
                className="font-maru rounded-full px-2 py-2 text-sm font-black text-[var(--dim)] active:scale-[0.98] disabled:opacity-40"
              >
                スキップ →
              </button>
            </div>
          </div>
        )}
      </div>
    </OneScreen>
  );
}
