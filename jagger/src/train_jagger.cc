// Jagger -- C++ implementation of Pattern-based Japanese Morphological Analyzer
//  $Id: train_jagger.cc 2152 2026-05-24 07:45:08Z ynaga $
// Copyright (c) 2022 Naoki Yoshinaga <ynaga@iis.u-tokyo.ac.jp>
#include <jagger.h>

#define FEAT_UNK "\t名詞,普通名詞,*,*"
#define FEAT_NUM "\t名詞,数詞,*,*"
#define FEAT_SYM "\t特殊,記号,*,*"

namespace jagger {
  struct pattern_builder { // build patterns from training data and dictinary
    void extract_patterns (const std::string& train, const std::vector <std::string>& dict) {
      static const int UC_SYM_BLOCK[][2] = { {0x0021, 0x002F}, {0x003A, 0x0040}, {0x005B, 0x0060}, {0x007B, 0x007E}, {0x00A1, 0x00BF}, {0x00D7, 0x00D7}, {0x00F7, 0x00F7}, {0x2000, 0x206F}, {0x20A0, 0x214F}, {0x2190, 0x2BFF}, {0x3000, 0x3004}, {0x3008, 0x303F}, {0x3200, 0x33FF}, {0xFE30, 0xFE4F}, {0xFE50, 0xFE6B}, {0xFF01, 0xFF0F}, {0xFF1A, 0xFF20}, {0xFF3B, 0xFF40}, {0xFF5B, 0xFF65}, {0xFFE0, 0xFFEF}, {0x10190, 0x1019C}, {0x1F000, 0x1FBFF}, {} }; // Unicode blocks for symbols
      static const char* const chars_[] = {"0123456789０１２３４５６７８９〇一二三四五六七八九十百千万億兆数・", "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZａｂｃｄｅｆｇｈｉｊｋｌｍｎｏｐｑｒｓｔｕｖｗｘｙｚＡＢＣＤＥＦＧＨＩＪＫＬＭＮＯＰＱＲＳＴＵＶＷＸＹＺ", "ァアィイゥウェエォオカガキギクグケゲコゴサザシジスズセゼソゾタダチヂッツヅテデトドナニヌネノハバパヒビピフブプヘベペホボポマミムメモャヤュユョヨラリルレロヮワヰヱヲンヴヵヶヷヸヹヺーヽヾヿ", 0}; // characters for concatenation
      bag_t <std::pair <std::string, int> >  pbag; // pattern -> pattern id (pi)
      std::vector <std::map <std::pair <int, int>, int> > pi2sficnt; // pi -> <shift, feature> -> count
      std::vector <std::map <int, int> > si2ti2fi; // seed -> core features -> features
      std::vector <int> ti2c; // counter to select core features for unseen seeds
      char cp2t[CP_MAX + 1] = {0}; // codepoint to character type
      _tbag.to_i ("\tBOS"); // 0 : BOS
      _tbag.to_i (FEAT_UNK); _tbag.to_i (FEAT_NUM); _tbag.to_i (FEAT_SYM);
      if (! dict.empty ()) { // read seeds from dictionary
        std::fprintf (stderr, "reading seed patterns from dictionary...");
        for (std::vector <std::string>::const_iterator it = dict.begin (); it != dict.end (); ++it) {
          FILE* fp = std::fopen (it->c_str (), "r");
          ERR_IF (! fp, "cannot read from %s\n", it->c_str ());
          for (char line[BUF_SIZE]; std::fgets (line, BUF_SIZE, fp); ) {
            const char *p (line), *c (*p == '"' ? ++p : p);
            const bool quoted = p != line;
            p = std::strchr (p, quoted ? '"' : ',') + quoted;
            ERR_IF (p - c - quoted > (1 << PAT_BITS), "increase PAT_BITS not to skip %s", std::string (line, p - line).c_str ());
            const int pi = pbag.to_i (std::make_pair (std::string (c, p - c - quoted), -1));
            char *f = const_cast <char*> (_strchr_n (++p, ',', 3));
            *f = '\t'; // POS starts with '\t'
            p = _strchr_n (f, ',', NUM_POS_FIELD);
            const int ti (_tbag.to_i (std::string (f, p - f))), fi (_fbag.to_i (f));
            si2ti2fi.resize (pbag.size ());
            si2ti2fi[pi].insert (std::make_pair (ti, fi)); // may not unique
          }
          std::fclose (fp);
        }
        std::fprintf (stderr, "done; %ld words, %ld features\n", si2ti2fi.size (), _fbag.size ());
      }
      const int num_seed = static_cast <int> (pbag.size ());
      std::fprintf (stderr, "registering characters that form unseen words...");
      for (int i (0); chars_[i]; ++i) // seed from numeric / alpha / kana
        for (const char *p (chars_[i]), *q (p); *p; pbag.to_i (std::make_pair (std::string (q, p - q), -1)), q = p)
          cp2t[byte2cp (&p)] = 1 << i;
      for (int i = 0; UC_SYM_BLOCK[i][0]; ++i)
        for (int j = UC_SYM_BLOCK[i][0]; j <= UC_SYM_BLOCK[i][1]; ++j) {
          int cp (j), b ((cp > 0xffff) + (cp > 0x7ff) + (cp > 0x7f));
          char u8[5] = { "\0\xc0\xe0\xf0"[b] };  // codepoint to utf8 bytes
          for (u8[0] |= cp >> (6 * b); b; cp >>= 6) u8[b--] = 0x80 | (cp & 0x3f);
          pbag.to_i (std::make_pair (&u8[0], -1));
        }
      std::fprintf (stderr, "done.\n");
      std::fprintf (stderr, "mining patterns from training data...");
      { // notations follow https://aclanthology.org/2023.acl-short.2/
        std::string cs; // surface strings
        std::vector <std::pair <int, std::string> > ss; // tokens <len(w), f>
        FILE* fp = std::fopen (train.c_str (), "r");
        ERR_IF (! fp, "cannot read from %s\n", train.c_str ());
        for (char line[BUF_SIZE]; std::fgets (line, BUF_SIZE, fp); )
          if (const char* f = std::strchr (line, '\t')) {
            cs.append (line, f - line);
            ss.push_back (std::make_pair (f - line, f));
          } else { // EOS
            for (int i (0), j (0), ti_prev (0); j < static_cast <int> (ss.size ()); i += ss[j].first, ++j) {
              const int shift = ss[j].first;
              const char*  fs = ss[j].second.c_str ();
              const std::string ts (fs, _strchr_n (fs, ',', NUM_POS_FIELD) - fs);
              const int fi (_fbag.to_i (ss[j].second)), ti (_tbag.to_i (ts));
              ERR_IF (shift >> PAT_BITS, "increase PAT_BITS not to skip %s", cs.substr (i, shift).c_str ()); // for empty dict
              for (size_t k = shift; i + k <= cs.size () && k <= (1 << PAT_BITS); k += u8_len (&cs[i + k])) {
                const int pi_max = pbag.size ();
                const int pi  = pbag.to_i (std::make_pair (cs.substr (i, k), -1));
                const int pi_ = pbag.to_i (std::make_pair (cs.substr (i, k), ti_prev));
                pi2sficnt.resize (pbag.size ());
                ++pi2sficnt[pi][std::make_pair (shift, fi)];
                ++pi2sficnt[pi_][std::make_pair (shift, fi)];
                if (pi >= pi_max) break; // skip pattern extension; heuristics
              }
              if (pbag.to_i (std::make_pair (cs.substr (i, shift), -1)) >= num_seed &&
                  check_ctype (&cs[i], shift, cp2t) != NUM) { // for unseen tokens
                ti2c.resize (_tbag.size (), 0); // fi -> _fbag.size (); bug fix
                ++ti2c[ti];
                const int pi = pbag.to_i (std::make_pair ("", ti_prev));
                pi2sficnt.resize (pbag.size ());
                ++pi2sficnt[pi][std::make_pair (0, _fbag.to_i (ts + UNK_LEMMA))];
              }
              ti_prev = ti;
            }
            cs.clear ();
            ss.clear ();
          }
        std::fclose (fp);
      }
      std::fprintf (stderr, "done; %ld pattern candidates\n", pbag.size ());
      { // pruning patterns
        ccedar::da <char> patterns;
        for (size_t i = 0; i < CP_MAX + 1 + _tbag.size (); ++i)
          _ccnt.push_back (std::make_pair (0, i));
        std::fprintf (stderr, "pruning patterns...");
        const size_t unk_ti = std::max_element (ti2c.begin (), ti2c.end ()) - ti2c.begin ();
        for (bag_t <std::pair <std::string, int> >::iter it = pbag.begin (); it != pbag.end (); ++it) {
          const std::string& c = it->first.first;
          int pi (it->second), ti_prev (it->first.second), shift (c.size ()), fi (0), count (0);
          if (pi2sficnt[pi].empty ()) { // unseen patterns from dictionary or characters
            if (pi < num_seed) { // dictionary words
              int ti = 0;
              const std::map <int, int>& ti2fi = si2ti2fi[pi];
              for (std::map <int, int>::const_iterator jt = ti2fi.begin (); jt != ti2fi.end (); ++jt)
                if (ti2c[jt->first] >= ti2c[ti])
                  ti = jt->first, fi = jt->second;
            } else
              switch (check_ctype (c.c_str (), shift, cp2t)) {
                case NUM:   fi = _fbag.to_i (FEAT_NUM UNK_LEMMA); break;
                case OTHER: fi = _fbag.to_i (FEAT_SYM UNK_LEMMA); break;
                default:    fi = _fbag.to_i (_tbag.to_v (unk_ti) + "," + c + "," + c  + ",*\n");
              }
          } else { // perform pruning for seen patterns
            std::vector <int> s2c ((1 << PAT_BITS) + 1, 0);
            const std::map <std::pair <int, int>, int>& sfi2c = pi2sficnt[pi];
            for (std::map <std::pair <int, int>, int>::const_iterator jt = sfi2c.begin (); jt != sfi2c.end (); ++jt)
              s2c[jt->first.first] += jt->second;
            shift = -std::distance (s2c.rend (), std::max_element (s2c.rbegin (), s2c.rend ())) - 1;
            for (std::map <std::pair <int, int>, int>::const_iterator jt = sfi2c.begin (); jt != sfi2c.end (); ++jt)
              if (jt->first.first == shift && jt->second > count)
                count = jt->second, fi = jt->first.second;  // used to s2c
            pattern_value_t *r = 0;
            for (size_t from (0), pos (0); pos < c.size (); ) {
              const int n_ = patterns.traverse (c.c_str (), from, pos, pos + 1);
              if (n_ == ccedar::NO_PATH)  break;
              if (n_ != ccedar::NO_VALUE) r = &_pi2info[n_].r;
            }
            if (r && shift == r->shift () && fi == r->fi ()) continue;
          }
          const int ctype = check_ctype (c.c_str (), shift, cp2t, shift ? ANY : OTHER); // NUM -> OTHER
          // count each character and prev POS for count-based indexing
          for (const char* p = c.c_str (); const int cp = byte2cp (&p); )
            _ccnt[cp].first += _ccnt[cp].first ? count : 1; // unsafe
          if (ti_prev != -1) // POS -> smaller id
            (_ccnt[CP_MAX + 1 + ti_prev].first += count) |= 1ull << 63;
          else // record surface-only patterns for pruning
            patterns.update (c.c_str (), c.size ()) = static_cast <int> (_pi2info.size ());
          _pi2info.push_back (pattern_info_t (c, ti_prev, count, shift, ctype, fi));
        }
      }
      std::fprintf (stderr, "done; %ld -> %ld patterns\n", pi2sficnt.size (), _pi2info.size ());
    }
    void write_patterns (const std::string& m) { // output compiled patterns
      std::fprintf (stderr, "building DA trie from patterns..");
      ccedar::da <int, KEY_BITS> da;
      std::vector <uint16_t> cp2i (_ccnt.size ()); // codepoint to count-aware id
      bag_t <std::string> fbag; // feature to count-aware id; repacking _fbag
      std::vector <pattern_value_t> p2v; // pattern id to value (stored in da)
      // save cp2i; POS must be
      std::sort (_ccnt.rbegin () + 1, _ccnt.rend () - 1);
      for (size_t i (1), j (0); i < _ccnt.size () && _ccnt[i].first > 0; ++i)
        if (_ccnt[i].first) cp2i[_ccnt[i].second] = ++j;
      _write_array (&cp2i[0], CP_MAX + 2, m + ".cp2i"); // store cp/BOS ids
      // print patterns and features
      FILE* fs_fp = std::fopen ((m + ".fs").c_str (), "wb");
      std::vector <size_t> offsets (1, 0);
      const uint16_t* const t2i = &cp2i[CP_MAX + 1]; // pos to id
      const std::string fs_unk = FEAT_UNK UNK_LEMMA;
      fbag.to_i (FEAT_UNK UNK_LEMMA);  // f0: unk
      offsets.push_back (std::fprintf (fs_fp, "%s", FEAT_UNK UNK_LEMMA));
      p2v.push_back (pattern_value_t (0, t2i[1], std::strlen (FEAT_UNK), std::strlen (FEAT_UNK UNK_LEMMA))); // unk; t1 = t[0], features (FEAT_UNK with zero offset)
      da.update (0, 0) = 0;
      std::sort (_pi2info.rbegin (), _pi2info.rend ()); // common to rare patterns
      FILE* fp = std::fopen (m.c_str (), "w");
      for (size_t pi = 0; pi < _pi2info.size (); ++pi) { // print pattern
        const pattern_info_t& pinfo = _pi2info[pi];
        pinfo.print (fp, _tbag, _fbag); // print pattern
        const std::string& surf (pinfo.surf), &fs (_fbag.to_v (pinfo.r.fi ()));
        uint32_t pos (_strchr_n (fs.c_str (), ',', NUM_POS_FIELD) - fs.c_str ());
        const int ti (_tbag.to_i (fs.substr (0, pos))), fi (fbag.to_i (fs.c_str ()));
        if (fi + 1 == static_cast <int> (offsets.size ())) // new feature string
          offsets.push_back (offsets.back () + std::fprintf (fs_fp, "%s", fs.c_str ()));
        p2v.push_back (pattern_value_t (pinfo.r.shift (), t2i[ti], pos, fs.size (), pinfo.r.ctype (), offsets[fi]));
        std::vector <int> pv;
        for (const char* p = surf.c_str (); *p; ) // pattern key
          pv.push_back (cp2i[byte2cp (&p)]);
        if (pinfo.ti_prev != -1) pv.push_back (t2i[pinfo.ti_prev]); // prev pos
        da.update (&pv[0], pv.size ()) = pi + 1; // remember to add unk offset
      }
      std::fclose (fp);
      std::fclose (fs_fp);
      // store double array while replacing value ids with actual values
      ccedar::da_ da_;
      da_.set_array (da.array (), da.size ());
      da_.set_values (&p2v[0], *std::max_element (t2i, t2i + _tbag.size ()));
      _write_array (da_.array (), da_.size (), m + ".da");
      std::fprintf (stderr, "done.\n");
    }
  private:
    bag_t <std::string> _tbag, _fbag;
    std::vector <pattern_info_t> _pi2info; // pi -> <surf, prev_pos, shift, fi, count>
    std::vector <std::pair <uint64_t, int> > _ccnt;
    template <typename T>
    static inline void _write_array (const T* const data, const size_t size, const std::string& fn) {
      FILE *fp = std::fopen (fn.c_str (), "wb");
      ERR_IF (! fp || std::fwrite (data, sizeof (T), size, fp) != size,
              "cannot write to %s", fn.c_str ());
      std::fclose (fp);
    }
    static const char* _strchr_n (const char* p, int c, int n) // find nth c
    { while (n-- > 0 && (p = std::strchr(p, c))) ++p; return p ? p - 1 : NULL; }
    // examine UTF8 sequence p consist of only numeric / alpha / kana characters
    static int check_ctype (const char* p, const int len, const char* cp2t, int n = ANY) {
      for (const char* end (p + len); n && p != end;) n &= cp2t[byte2cp (&p)];
      return n;
    }
  };
}

int main (int argc, char** argv) {
  std::string m, train;
  std::vector <std::string> dict;
  { // options (minimal)
    for (int opt = 0; (opt = getopt (argc, argv, "m:d:u:")) != -1; )
      if      (opt == 'm') { m = optarg; m += "/patterns"; }
      else if (opt == 'd') dict.insert (dict.begin (), optarg);
      else if (opt == 'u') dict.push_back (optarg);
    if (optind == argc || m.empty ()) errx (1, "Extract patterns for Jagger from dictionary and training data\nCopyright (c) 2023-present Naoki Yoshinaga. All rights reserved.\n\nUsage: %s [OPTIONS] train\n\nOptions:\n  -m DIR      Directory to store patterns\n  -d FILE     Dictionary file in CSV format\n  -u FILE     User-defined dictionary file in CSV format\n", argv[0]);
    train = argv[optind];
  }
  jagger::pattern_builder builder;
  builder.extract_patterns (train, dict);
  builder.write_patterns (m);
  return 0;
}
