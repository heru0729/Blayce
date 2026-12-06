from __future__ import annotations

import sys
import threading
import unittest
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parent))

from nexus_agent_orchestrator import (  # noqa: E402
    AgentOrchestrator,
    AgentPlanError,
    AgentRun,
    AgentTask,
    tasks_from_plan,
)


class OrchestratorTest(unittest.TestCase):
    def test_runs_in_dependency_order_and_shares_results(self):
        seen: list[str] = []

        def runner(task, completed):
            seen.append(task.id)
            if task.depends_on:
                for dependency in task.depends_on:
                    self.assertIn(dependency, completed)
            return SimpleNamespace(
                text=f"result:{task.id}",
                messages=[{"role": "assistant", "content": task.id}],
                executions=[],
            )

        tasks = [
            AgentTask("write", "write", depends_on=("plan",)),
            AgentTask("plan", "plan"),
            AgentTask("review", "review", depends_on=("write",)),
        ]
        run = AgentOrchestrator(runner).run(tasks)
        self.assertEqual([item.id for item in run.tasks],
                         ["plan", "write", "review"])
        self.assertEqual(seen, ["plan", "write", "review"])
        self.assertTrue(all(item.status == "ok" for item in run.tasks))
        self.assertEqual(run.tasks[-1].text, "result:review")

    def test_rejects_cycles_and_unknown_dependencies(self):
        cycle = [
            AgentTask("a", "a", depends_on=("b",)),
            AgentTask("b", "b", depends_on=("a",)),
        ]
        with self.assertRaises(AgentPlanError):
            AgentOrchestrator.validate(cycle, max_tasks=4)
        unknown = [AgentTask("a", "a", depends_on=("missing",))]
        with self.assertRaises(AgentPlanError):
            AgentOrchestrator.validate(unknown, max_tasks=4)
        duplicate = [AgentTask("a", "a"), AgentTask("a", "b")]
        with self.assertRaises(AgentPlanError):
            AgentOrchestrator.validate(duplicate, max_tasks=4)

    def test_stops_on_error_by_default(self):
        def runner(task, completed):
            if task.id == "bad":
                raise RuntimeError("boom")
            return SimpleNamespace(text=task.id, messages=[], executions=[])

        tasks = [AgentTask("bad", "bad"), AgentTask("after", "after")]
        run = AgentOrchestrator(runner).run(tasks)
        self.assertTrue(run.stopped_on_error)
        self.assertEqual(len(run.tasks), 1)
        self.assertEqual(run.tasks[0].status, "error")
        self.assertIn("boom", run.tasks[0].error)

    def test_cancel_between_tasks(self):
        cancel = threading.Event()

        def runner(task, completed):
            cancel.set()
            return SimpleNamespace(text=task.id, messages=[], executions=[])

        run = AgentOrchestrator(runner, cancel_event=cancel).run(
            [AgentTask("one", "one"), AgentTask("two", "two")]
        )
        self.assertTrue(run.cancelled)
        self.assertEqual([item.id for item in run.tasks], ["one"])

    def test_resume_skips_completed_tasks(self):
        calls: list[str] = []

        def runner(task, completed):
            calls.append(task.id)
            return SimpleNamespace(text=task.id, messages=[], executions=[])

        tasks = [AgentTask("one", "one"), AgentTask("two", "two")]
        first = AgentOrchestrator(runner).run(tasks)
        encoded = first.to_json()
        restored = AgentRun.from_json(encoded)
        second = AgentOrchestrator(runner).run(tasks, previous=restored)
        self.assertEqual(calls, ["one", "two"])
        self.assertEqual([item.id for item in second.tasks], ["one", "two"])

    def test_max_task_limit(self):
        with self.assertRaises(AgentPlanError):
            AgentOrchestrator.validate(
                [AgentTask("a", "a"), AgentTask("b", "b")], max_tasks=1
            )

    def test_plan_loader_accepts_dict_and_list(self):
        tasks = tasks_from_plan({
            "tasks": [
                {"id": "plan", "prompt": "plan", "role": "planner",
                 "max_tokens": 64},
                {"id": "work", "prompt": "work", "depends_on": "plan"},
                {"id": "review", "prompt": "review",
                 "depends_on": ["work"], "model": "m"},
            ]
        })
        self.assertEqual([t.id for t in tasks], ["plan", "work", "review"])
        self.assertEqual(tasks[0].role, "planner")
        self.assertEqual(tasks[0].max_tokens, 64)
        self.assertEqual(tasks[1].depends_on, ("plan",))
        self.assertEqual(tasks[2].depends_on, ("work",))
        self.assertEqual(tasks[2].model, "m")
        self.assertEqual(len(tasks_from_plan([{"id": "a", "prompt": "a"}])), 1)

    def test_plan_loader_rejects_bad_input(self):
        with self.assertRaises(AgentPlanError):
            tasks_from_plan({"tasks": "nope"})
        with self.assertRaises(AgentPlanError):
            tasks_from_plan({"tasks": [42]})
        with self.assertRaises(AgentPlanError):
            tasks_from_plan({"tasks": [{"id": "a", "prompt": "a",
                                        "depends_on": 3}]})
        with self.assertRaises(AgentPlanError):
            tasks_from_plan({"tasks": [{"id": "a", "prompt": "a",
                                        "max_tokens": "many"}]})


if __name__ == "__main__":
    unittest.main()
