// loss.h — Sıra numarasından kayıp paket sayacı (ağ geçidi üzerinde çalışır)
//
// Her etiket için bir Counter tutulur. Her gelen pakette update(seq) çağrılır:
//   N_beklenen = ilk paketten son pakete kadar sıra numarasının ilerlediği adım sayısı + 1
//   N_alınan   = kopyalar ayıklandıktan sonra alınan farklı sıra numarası sayısı
//   Kayıp (%)  = (N_beklenen − N_alınan) / N_beklenen × 100
// Sıra numarası uint16'dır; 65535'ten 0'a dönüş seq_delta ile doğru sayılır.
// Bu dosya Arduino'ya bağımlı değildir; bilgisayarda tests/test_core.cpp ile test edilir.
#pragma once
#include <stdint.h>
#include "contract.h"

namespace loss {

enum class Result : uint8_t {
  NEW,        // yeni sıra numarası: kayda ve alarma girer
  DUPLICATE,  // aynı veya çok yakın eski bir sıra numarasının kopyası: alarma girmez
  RESTART     // büyük geri sıçrama: etiket yeniden başlamış; sayım yeni bir bölümle sürer
};

// Son sıra numarasından en çok bu kadar geride kalan paket "gecikmiş kopya" sayılır.
// Daha geride kalan paket, etiketin yeniden başladığı (sayacın sıfırlandığı) anlamına gelir.
constexpr uint16_t STALE_WINDOW = 16;

struct Counter {
  bool     started  = false;
  uint16_t last     = 0;
  uint32_t expected = 0;   // N_beklenen
  uint32_t received = 0;   // N_alınan
  uint32_t dups     = 0;   // ayıklanan kopya sayısı
  uint32_t restarts = 0;   // etiketin yeniden başlama sayısı

  Result update(uint16_t seq) {
    if (!started) {
      started = true; last = seq; expected = 1; received = 1;
      return Result::NEW;
    }
    uint16_t d = contract::seq_delta(last, seq);
    if (d == 0) { ++dups; return Result::DUPLICATE; }
    if (d < 32768) {                       // ileri adım; d − 1 paket kaybolmuş
      expected += d; ++received; last = seq;
      return Result::NEW;
    }
    uint16_t back = (uint16_t)(0u - d);    // geriye doğru adım sayısı
    if (back <= STALE_WINDOW) { ++dups; return Result::DUPLICATE; }
    ++restarts; expected += 1; ++received; last = seq;   // yeni bölüm başlar
    return Result::RESTART;
  }

  uint32_t lost() const { return expected - received; }

  // Yüzde × 100 (ör. 312 = %3,12). Bölme hatasını önlemek için tam sayı kullanılır.
  uint32_t loss_centi_pct() const {
    return expected == 0 ? 0 : (uint32_t)(((uint64_t)lost() * 10000u) / expected);
  }
};

}  // namespace loss
