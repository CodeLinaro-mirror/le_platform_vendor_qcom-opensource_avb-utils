
all:
	$(MAKE) -C libeavbfe
	$(MAKE) -C eavbfe_app

clean:
	$(MAKE) -C libeavbfe clean
	$(MAKE) -C eavbfe_app clean
