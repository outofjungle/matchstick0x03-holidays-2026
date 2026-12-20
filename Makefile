.PHONY: colortest holiday flash-colortest flash-holiday monitor clean

colortest:
	pio run -e colortest

holiday:
	pio run -e holiday

flash-colortest:
	pio run -e colortest -t upload && pio device monitor

flash-holiday:
	pio run -e holiday -t upload && pio device monitor

monitor:
	pio device monitor

clean:
	pio run -t clean
