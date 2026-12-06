"""Bounded multi-agent orchestration for NEXUS.

The runtime serves one generation at a time, so this coordinator runs tasks
sequentially. It provides the parts that are missing from the single
``NexusMCPAgent`` loop:

- explicit task graph (dependencies, cycle detection, task limit)
- result sharing through dependency results
- cancellation between tasks
- failure isolation / optional stop-on-error
- serializable run log for resume

The model-facing runner is injected, so this module is usable with
``NexusMCPAgent`` or any other bounded agent implementation without importing
the HTTP client. It does not invent automatic task splitting; callers provide
the tasks.
"""

from __future__ import annotations

import json
import threading
import time
from dataclasses import asdict, dataclass, field
from typing import Any, Callable, Mapping, Sequence


class AgentPlanError(ValueError):
    pass


@dataclass(frozen=True)
class AgentTask:
    id: str
    prompt: str
    role: str = "worker"
    model: str | None = None
    max_tokens: int = 256
    depends_on: tuple[str, ...] = ()


@dataclass
class AgentTaskResult:
    id: str
    status: str
    text: str = ""
    error: str = ""
    started_at: float = 0.0
    elapsed_seconds: float = 0.0
    executions: int = 0
    messages: list[dict[str, Any]] = field(default_factory=list)


@dataclass
class AgentRun:
    tasks: list[AgentTaskResult] = field(default_factory=list)
    cancelled: bool = False
    stopped_on_error: bool = False

    def completed_ids(self) -> set[str]:
        return {task.id for task in self.tasks if task.status == "ok"}

    def to_json(self) -> str:
        return json.dumps(
            {
                "tasks": [asdict(task) for task in self.tasks],
                "cancelled": self.cancelled,
                "stopped_on_error": self.stopped_on_error,
            },
            ensure_ascii=False,
            indent=2,
        )

    @classmethod
    def from_json(cls, payload: str) -> "AgentRun":
        raw = json.loads(payload)
        run = cls(
            cancelled=bool(raw.get("cancelled", False)),
            stopped_on_error=bool(raw.get("stopped_on_error", False)),
        )
        for item in raw.get("tasks", []):
            run.tasks.append(
                AgentTaskResult(
                    id=str(item.get("id", "")),
                    status=str(item.get("status", "error")),
                    text=str(item.get("text", "")),
                    error=str(item.get("error", "")),
                    started_at=float(item.get("started_at", 0.0)),
                    elapsed_seconds=float(item.get("elapsed_seconds", 0.0)),
                    executions=int(item.get("executions", 0)),
                    messages=list(item.get("messages", [])),
                )
            )
        return run


Runner = Callable[
    [AgentTask, Mapping[str, AgentTaskResult]], Any
]


class AgentOrchestrator:
    """Sequential, bounded, resumable task graph runner."""

    def __init__(
        self,
        runner: Runner,
        *,
        max_tasks: int = 8,
        stop_on_error: bool = True,
        cancel_event: threading.Event | None = None,
    ):
        if max_tasks < 1:
            raise AgentPlanError("max_tasks must be at least 1")
        self.runner = runner
        self.max_tasks = max_tasks
        self.stop_on_error = stop_on_error
        self.cancel_event = cancel_event

    @staticmethod
    def validate(tasks: Sequence[AgentTask], *, max_tasks: int) -> list[AgentTask]:
        if not tasks:
            raise AgentPlanError("an agent plan needs at least one task")
        if len(tasks) > max_tasks:
            raise AgentPlanError(
                f"agent plan has {len(tasks)} tasks; limit is {max_tasks}"
            )
        by_id: dict[str, AgentTask] = {}
        for task in tasks:
            if not task.id:
                raise AgentPlanError("every task needs a non-empty id")
            if task.id in by_id:
                raise AgentPlanError(f"duplicate task id: {task.id}")
            if not task.prompt.strip():
                raise AgentPlanError(f"task {task.id} has an empty prompt")
            by_id[task.id] = task
        for task in tasks:
            for dependency in task.depends_on:
                if dependency not in by_id:
                    raise AgentPlanError(
                        f"task {task.id} depends on unknown task {dependency}"
                    )
                if dependency == task.id:
                    raise AgentPlanError(
                        f"task {task.id} cannot depend on itself"
                    )
        # Cycle detection with DFS.
        visiting: set[str] = set()
        finished: set[str] = set()

        def visit(task_id: str) -> None:
            if task_id in finished:
                return
            if task_id in visiting:
                raise AgentPlanError(f"dependency cycle at task {task_id}")
            visiting.add(task_id)
            for dependency in by_id[task_id].depends_on:
                visit(dependency)
            visiting.remove(task_id)
            finished.add(task_id)

        for task in tasks:
            visit(task.id)
        return tasks

    def _order(self, tasks: Sequence[AgentTask]) -> list[AgentTask]:
        by_id = {task.id: task for task in tasks}
        ordered: list[AgentTask] = []
        done: set[str] = set()
        remaining = list(tasks)
        while remaining:
            progress = False
            for task in list(remaining):
                if all(dependency in done for dependency in task.depends_on):
                    ordered.append(task)
                    done.add(task.id)
                    remaining.remove(task)
                    progress = True
            if not progress:
                raise AgentPlanError("agent plan cannot be ordered")
        return ordered

    def run(
        self,
        tasks: Sequence[AgentTask],
        *,
        previous: AgentRun | Mapping[str, AgentTaskResult] | None = None,
    ) -> AgentRun:
        self.validate(tasks, max_tasks=self.max_tasks)
        run = AgentRun()
        completed: dict[str, AgentTaskResult] = {}
        if isinstance(previous, AgentRun):
            for result in previous.tasks:
                if result.status == "ok":
                    completed[result.id] = result
        elif previous is not None:
            completed.update(previous)

        for task in self._order(tasks):
            if self.cancel_event is not None and self.cancel_event.is_set():
                run.cancelled = True
                break
            if task.id in completed:
                run.tasks.append(completed[task.id])
                continue
            missing = [
                dependency
                for dependency in task.depends_on
                if dependency not in completed
            ]
            if missing:
                result = AgentTaskResult(
                    id=task.id,
                    status="skipped",
                    error="missing completed dependency: " + ", ".join(missing),
                )
                run.tasks.append(result)
                if self.stop_on_error:
                    run.stopped_on_error = True
                    break
                continue
            started = time.time()
            try:
                output = self.runner(task, completed)
                text = getattr(output, "text", None)
                if text is None and hasattr(output, "chat"):
                    text = getattr(output.chat, "text", "")
                if text is None:
                    text = str(output or "")
                messages = list(getattr(output, "messages", []))
                executions = len(getattr(output, "executions", []) or [])
                result = AgentTaskResult(
                    id=task.id,
                    status="ok",
                    text=str(text),
                    started_at=started,
                    elapsed_seconds=time.time() - started,
                    executions=executions,
                    messages=messages,
                )
                completed[task.id] = result
            except Exception as error:  # Preserve the real error in the run log.
                result = AgentTaskResult(
                    id=task.id,
                    status="error",
                    error=f"{type(error).__name__}: {error}",
                    started_at=started,
                    elapsed_seconds=time.time() - started,
                )
                if self.stop_on_error:
                    run.stopped_on_error = True
            run.tasks.append(result)
            if result.status != "ok" and self.stop_on_error:
                break
        return run
