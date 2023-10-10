
all: 
	$(MAKE) -C libeavbfe

clean:
	$(MAKE) -C libeavbfe clean
	$(MAKE) -C eavbfe_app clean