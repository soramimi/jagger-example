
    MODEL := jagger/model/kwdlc

run:
	cd bin && ./jagger <a.txt


train:
	./jagger/src/train_jagger -m dic -d ${MODEL}/dict ${MODEL}/train.JAG -u userdict

reset:
	rm -fr jagger

	tar zxvf files/jagger-latest.tar.gz
	mv jagger-2026-05-25 jagger

	cd jagger && tar zxvf ../files/mecab-jumandic-7.0-20130310.tar.gz 
	#cd jagger && patch -p0 < ../files/mecab-jumandic-7.0-20130310.patch
	
	cd jagger && git clone https://github.com/ku-nlp/KWDLC

configure:
	cd jagger && ./configure

build:
	cd jagger && make model

download:
	wget http://www.tkl.iis.u-tokyo.ac.jp/~ynaga/jagger/jagger-latest.tar.gz -O files/jagger-latest.tar.gz
	wget https://github.com/shogo82148/mecab/releases/download/v0.996.13/mecab-jumandic-7.0-20130310.tar.gz -O files/mecab-jumandic-7.0-20130310.tar.gz
	wget https://www.tkl.iis.u-tokyo.ac.jp/~ynaga/jagger/mecab-jumandic-7.0-20130310.patch -O files/mecab-jumandic-7.0-20130310.patch
	

.PHONY: run train reset build download
