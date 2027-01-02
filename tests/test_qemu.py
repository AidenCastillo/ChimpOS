class TestShellCommands:
    def test_keyboard_backspace(self, qemu):
        start = qemu.output.position()
        qemu.send_text("echo qemutest123x")
        qemu.send_key("backspace")
        qemu.send_key("ret")

        output = qemu.output.wait_for_text(qemu.prompt, timeout=10, start=start)
        assert output.endswith(qemu.prompt)
        assert "qemutest123\n" in output
        assert "qemutest123x\n" not in output

    def test_exec_helloworld(self, qemu):
        output = qemu.command("exec helloworld", timeout=30)

        assert "Sum of primes: 454396537\n" in output
        assert "Process exited with code: 454396537\n" in output
        assert output.endswith(qemu.prompt)

    def test_exec_multiple_user_programs(self, qemu):
        # TODO: fix python shifted key sending, currently shift is not sent correctly when doing uppercase letters, so we have to send the shift key manually
        start = qemu.output.position()
        qemu.send_text("exec terminal")
        qemu.qmp.execute(
            "input-send-event",
            {
                "events": [
                    {
                        "type": "key",
                        "data": {
                            "down": True,
                            "key": {"type": "qcode", "data": "shift"},
                        },
                    }
                ]
            },
        )
        qemu.send_key("p")
        qemu.qmp.execute(
            "input-send-event",
            {
                "events": [
                    {
                        "type": "key",
                        "data": {
                            "down": False,
                            "key": {"type": "qcode", "data": "shift"},
                        },
                    }
                ]
            },
        )
        qemu.send_text("rog")
        qemu.send_key("ret")
        terminal_output = qemu.output.wait_for_text(
            qemu.prompt, timeout=30, start=start
        )
        assert "Hello from user program terminalProg!\n" in terminal_output
        assert "Process exited with code: 0\n" in terminal_output

        hello_output = qemu.command("exec helloworld", timeout=30)
        assert "Sum of primes: 454396537\n" in hello_output
        assert "Process exited with code: 454396537\n" in hello_output

        hello_output = qemu.command("exec helloworld", timeout=30)
        assert "Sum of primes: 454396537\n" in hello_output
        assert "Process exited with code: 454396537\n" in hello_output

    def test_preemptive_process_context_switch(self, qemu):
        output = qemu.command("exec helloworld", timeout=30)
        assert "Process exited with code: 454396537\n" in output

        output = qemu.command("test", timeout=10)

        process_result = next(
            line for line in output.splitlines()
            if "preemptive_context_switch:" in line
        )
        assert "PASS" in process_result, output
        assert output.endswith(qemu.prompt)
