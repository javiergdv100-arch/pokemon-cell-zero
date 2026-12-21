/* ============================================================
   POKÉMON CELL ZERO — ordenador retro interactivo
   Uso:  PCZero.mount(document.getElementById("pc-mount"))
   ============================================================ */
(function () {
  "use strict";

  var R = "../models/hierba/renders/";
  var SPR = "../assets/sprites/";

  var CATS = [
    {
      key: "1", name: "MODELOS 3D", kind: "img",
      items: [
        { t: "Penacho · vista 2.5D", d: "Hierba alta · 12 hojas · 22 tris por hoja", src: R + "01_tuft_25d.png" },
        { t: "Penacho · perspectiva", d: "Low-poly con pliegue central y 5 tramos", src: R + "02_tuft_persp.png" },
        { t: "Textura pixel procedural", d: "Rejilla 5×13 por UV · rampa de 8 tonos + dither", src: R + "06_detalle_tuft.png" },
        { t: "Tile 1 m", d: "4 penachos · Geometry Nodes · densidad 4,5", src: R + "03_tile_25d.png" },
        { t: "Campo 6×6 m", d: "Densidad 6/m² · 2.808 hojas instanciadas", src: R + "04_campo_25d.png" },
        { t: "Campo · vista baja", d: "2.5D con sombras suaves", src: R + "05_campo_persp.png" }
      ]
    },
    {
      key: "2", name: "SPRITES", kind: "strip",
      items: [
        { t: "Pikachu", d: "Sprite animado frontal", src: SPR + "sprites/Front/PIKACHU.png" },
        { t: "Charizard", d: "Sprite animado frontal", src: SPR + "sprites/Front/CHARIZARD.png" },
        { t: "Venusaur", d: "Sprite animado frontal", src: SPR + "sprites/Front/VENUSAUR.png" },
        { t: "Blastoise", d: "Sprite animado frontal", src: SPR + "sprites/Front/BLASTOISE.png" },
        { t: "Gengar", d: "Sprite animado frontal", src: SPR + "sprites/Front/GENGAR.png" },
        { t: "Lucario", d: "Sprite animado frontal", src: SPR + "sprites/Front/LUCARIO.png" },
        { t: "Gardevoir", d: "Sprite animado frontal", src: SPR + "sprites/Front/GARDEVOIR.png" },
        { t: "Dragonite", d: "Sprite animado frontal", src: SPR + "sprites/Front/DRAGONITE.png" },
        { t: "Snorlax", d: "Sprite animado frontal", src: SPR + "sprites/Front/SNORLAX.png" },
        { t: "Mew", d: "Sprite animado frontal", src: SPR + "sprites/Front/MEW.png" }
      ]
    },
    {
      key: "3", name: "ENTRENADORES", kind: "pixel",
      items: [
        { t: "Héroe", d: "Entrenador · 80×80 px", src: SPR + "sprites-trainers/front/hero.png" },
        { t: "Heroína", d: "Entrenadora · 80×80 px", src: SPR + "sprites-trainers/front/heroine.png" },
        { t: "Rojo", d: "Entrenador · 80×80 px", src: SPR + "sprites-trainers/front/red.png" },
        { t: "Azul", d: "Entrenador · 80×80 px", src: SPR + "sprites-trainers/front/blue.png" },
        { t: "Lance", d: "Entrenador · 80×80 px", src: SPR + "sprites-trainers/front/lance.png" },
        { t: "Steven", d: "Entrenador · 80×80 px", src: SPR + "sprites-trainers/front/steven.png" },
        { t: "Brock", d: "Entrenador · 80×80 px", src: SPR + "sprites-trainers/front/brock.png" },
        { t: "Misty", d: "Entrenadora · 80×80 px", src: SPR + "sprites-trainers/front/misty.png" }
      ]
    },
    {
      key: "4", name: "ESCENARIOS", kind: "img",
      items: [
        { t: "Bosque", d: "Escenario de combate · 800×480", src: SPR + "escenarios/otros/bg-forest.jpg" },
        { t: "Pradera", d: "Escenario de combate · 800×480", src: SPR + "escenarios/otros/bg-meadow.jpg" },
        { t: "Playa", d: "Escenario de combate · 800×480", src: SPR + "escenarios/otros/bg-beach.jpg" },
        { t: "Ciudad", d: "Escenario de combate · 800×480", src: SPR + "escenarios/otros/bg-city.jpg" },
        { t: "Biblioteca", d: "Escenario de combate · 800×480", src: SPR + "escenarios/otros/bg-library.png" },
        { t: "Alto Mando · Drake", d: "Escenario de combate · 800×480", src: SPR + "escenarios/otros/bg-elite4drake.png" },
        { t: "Pilar del Cielo", d: "Escenario de combate · 800×480", src: SPR + "escenarios/otros/bg-skypillar.jpg" },
        { t: "Mar de Hoenn", d: "Escenario de combate · 800×480", src: SPR + "escenarios/otros/bg-orassea.png" }
      ]
    },
    {
      key: "5", name: "OBJETOS", kind: "pixel",
      items: [
        { t: "Master Ball", d: "Objeto · 30×30 px", src: SPR + "sprites-master/items/master-ball.png" },
        { t: "Ultra Ball", d: "Objeto · 30×30 px", src: SPR + "sprites-master/items/ultra-ball.png" },
        { t: "Great Ball", d: "Objeto · 30×30 px", src: SPR + "sprites-master/items/great-ball.png" },
        { t: "Poké Ball", d: "Objeto · 30×30 px", src: SPR + "sprites-master/items/poke-ball.png" },
        { t: "Caramelo Raro", d: "Objeto · 30×30 px", src: SPR + "sprites-master/items/rare-candy.png" },
        { t: "Poción", d: "Objeto · 30×30 px", src: SPR + "sprites-master/items/potion.png" },
        { t: "Repartir Exp", d: "Objeto · 30×30 px", src: SPR + "sprites-master/items/exp-share.png" },
        { t: "Amuleto Iris", d: "Objeto · 30×30 px", src: SPR + "sprites-master/items/shiny-charm.png" },
        { t: "Piedra Trueno", d: "Objeto · 30×30 px", src: SPR + "sprites-master/items/thunder-stone.png" },
        { t: "Anillo Z", d: "Objeto · 30×30 px", src: SPR + "sprites-master/items/z-ring.png" }
      ]
    }
  ];

  function esc(s) {
    return String(s).replace(/[&<>"]/g, function (c) {
      return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c];
    });
  }

  function buildHTML() {
    var catKeys = CATS.map(function (c, i) {
      var label = c.name === "ENTRENADORES" ? "ENTRENAD." : c.name;
      return '<button class="key fn catkey" data-cat="' + i + '" title="' + esc(c.name) + '"><i>' + c.key + '</i>' + esc(label) + "</button>";
    }).join("");

    var row2 = ['ESC', 'TAB', 'Q', 'W', 'E', 'R', 'T'].map(function (k) {
      return '<span class="key deco">' + k + "</span>";
    }).join("") +
      '<span style="flex:1"></span>' +
      '<button class="key fn" id="k-prev" title="Anterior">&larr;</button>' +
      '<button class="key fn" id="k-next" title="Siguiente">&rarr;</button>';

    var row3 =
      '<span class="key deco">MAYÚS</span>' +
      '<span class="key deco">CTRL</span>' +
      '<button class="key fn space" id="k-space" title="Siguiente">ESPACIO · SIGUIENTE</button>' +
      '<button class="key fn" id="k-enter" title="Aleatorio">⏎ ALEATORIO</button>';

    return '' +
      '<div class="pc" id="pc-root">' +
      '  <div class="pc-top">' +
      '    <div class="crt-bezel">' +
      '      <div class="crt" id="crt">' +
      '        <div class="crt-content">' +
      '          <img id="scr-img" alt="">' +
      '          <div id="scr-strip" aria-hidden="true"></div>' +
      '        </div>' +
      '        <div class="crt-osd"><span id="scr-cat"></span><span id="scr-idx"></span></div>' +
      '        <div class="crt-caption"><b id="scr-title"></b><span id="scr-desc"></span></div>' +
      '        <div class="crt-boot" id="scr-boot"></div>' +
      '        <div class="crt-scan"></div>' +
      '        <div class="crt-glare"></div>' +
      '      </div>' +
      '    </div>' +
      '    <div class="pc-right">' +
      '      <div class="grille">' +
      '        <div class="grille-slats"></div>' +
      '        <div class="brand">CELL<span>ZERO</span><small>CZ-79</small></div>' +
      '      </div>' +
      '      <div class="pc-side">' +
      '        <button class="btn-ch" id="btn-prev" aria-label="Anterior">&larr;</button>' +
      '        <button class="btn-ch" id="btn-next" aria-label="Siguiente">&rarr;</button>' +
      '        <button class="led-wrap" id="btn-power" aria-label="Encender o apagar"><span class="led" id="led"></span><small>PWR</small></button>' +
      '      </div>' +
      '    </div>' +
      '  </div>' +
      '  <div class="pc-deck">' +
      '    <div class="kbd">' +
      '      <div class="krow">' + catKeys + '</div>' +
      '      <div class="krow">' + row2 + '</div>' +
      '      <div class="krow">' + row3 + '</div>' +
      '    </div>' +
      '    <div class="accents">' +
      '      <button class="key big cream" id="btn-run">RUN</button>' +
      '      <button class="key big red" id="btn-stop">STOP</button>' +
      '    </div>' +
      '  </div>' +
      '  <div class="pc-lip"></div>' +
      "</div>";
  }

  function mount(el, opts) {
    opts = opts || {};
    var cover = !!opts.cover;
    el.innerHTML = buildHTML();

    var pc = el.querySelector("#pc-root");
    var crt = el.querySelector("#crt");
    var img = el.querySelector("#scr-img");
    var stripEl = el.querySelector("#scr-strip");
    var bootEl = el.querySelector("#scr-boot");
    var catEl = el.querySelector("#scr-cat");
    var idxEl = el.querySelector("#scr-idx");
    var titleEl = el.querySelector("#scr-title");
    var descEl = el.querySelector("#scr-desc");
    var catKeys = Array.prototype.slice.call(el.querySelectorAll(".catkey"));

    if (cover) {
      pc.classList.add("cover-mode");
      img.onload = function () { img.style.display = "block"; };
      img.src = opts.src || R + "04_campo_25d.png";
      img.alt = "Pokémon Cell Zero";
      crt.classList.add("show-img");
      return { destroy: function () {} };
    }

    var cat = 0, idx = 0, on = true, booted = false;
    var stripRaf = null, stripLoad = null;

    function stopStrip() {
      if (stripRaf) { cancelAnimationFrame(stripRaf); stripRaf = null; }
      if (stripLoad) { stripLoad.onload = null; stripLoad = null; }
      stripEl.style.backgroundImage = "";
    }

    function fitPixel() {
      var nw = img.naturalWidth || 80, nh = img.naturalHeight || 80;
      var maxH = crt.clientHeight * 0.56, maxW = crt.clientWidth * 0.66;
      var k = Math.max(1, Math.floor(Math.min(maxH / nh, maxW / nw)));
      img.style.width = (nw * k) + "px";
      img.style.height = (nh * k) + "px";
    }

    function startStrip(it) {
      var c = CATS[cat];
      stripEl.style.backgroundImage = 'url("' + it.src + '")';
      stripLoad = new Image();
      stripLoad.onload = function () {
        var nw = stripLoad.naturalWidth, nh = stripLoad.naturalHeight;
        var frames = Math.max(1, Math.round(nw / nh));
        var maxH = Math.min(crt.clientHeight * 0.52, 250);
        var scale = Math.max(1, Math.floor(maxH / nh));
        var dispH = nh * scale, dispW = dispH;
        stripEl.style.width = dispW + "px";
        stripEl.style.height = dispH + "px";
        stripEl.style.backgroundSize = (nw * scale) + "px " + (nh * scale) + "px";
        stripEl.style.backgroundPosition = "0px 0px";
        descEl.textContent = it.d + " · " + frames + " fotogramas";
        var f = 0, acc = 0, last = performance.now();
        function step(now) {
          acc += now - last;
          last = now;
          if (acc > 70) {
            acc = 0;
            f = (f + 1) % frames;
            stripEl.style.backgroundPosition = (-f * dispW) + "px 0px";
          }
          stripRaf = requestAnimationFrame(step);
        }
        stripRaf = requestAnimationFrame(step);
      };
      stripLoad.src = it.src;
    }

    function show(newCat, newIdx) {
      var c = CATS[(newCat + CATS.length) % CATS.length];
      cat = CATS.indexOf(c);
      idx = ((newIdx % c.items.length) + c.items.length) % c.items.length;
      var it = c.items[idx];

      catKeys.forEach(function (b, i) { b.classList.toggle("active", i === cat); });
      catEl.textContent = c.name;
      var n = c.items.length;
      idxEl.textContent = ("0" + (idx + 1)).slice(-2) + "/" + ("0" + n).slice(-2);
      titleEl.textContent = it.t;
      descEl.textContent = it.d;

      stopStrip();
      crt.classList.remove("show-img", "show-strip");
      img.classList.remove("pixel");
      img.style.width = "";
      img.style.height = "";
      img.style.removeProperty("display");

      if (c.kind === "strip") {
        img.removeAttribute("src");
        crt.classList.add("show-strip");
        startStrip(it);
      } else {
        img.onload = function () {
          if (c.kind === "pixel") fitPixel();
        };
        img.classList.toggle("pixel", c.kind === "pixel");
        img.src = it.src;
        img.alt = it.t;
        crt.classList.add("show-img");
      }

      crt.classList.remove("color");
      void crt.offsetWidth;
      crt.classList.add("color");
    }

    function step(d) {
      if (!on) return;
      show(cat, idx + d);
    }

    function randomItem() {
      if (!on) return;
      var c = CATS[cat];
      show(cat, Math.floor(Math.random() * c.items.length));
    }

    function boot() {
      booted = false;
      crt.classList.add("booting");
      var lines = [
        "CELL ZERO BIOS v0.1",
        "CPU PIXEL-8 @ 4 MHz · RAM 64K OK",
        "DISCO: 13.433 SPRITES · 6 RENDERS",
        "CARGANDO MODELOS 3D"
      ];
      var li = 0;
      function tick() {
        if (li < lines.length) {
          bootEl.innerHTML = lines.slice(0, li + 1).map(esc).join("<br>") + '<br><span class="cur"></span>';
          li++;
          setTimeout(tick, 230);
        } else {
          crt.classList.remove("booting");
          booted = true;
          show(cat, idx);
        }
      }
      tick();
    }

    function setPower(v) {
      if (v === on) return;
      on = v;
      pc.classList.toggle("off", !on);
      if (!on) {
        stopStrip();
      } else {
        booted = false;
        boot();
      }
    }

    // ---- eventos ----
    catKeys.forEach(function (b) {
      b.addEventListener("click", function () {
        if (!on) return;
        show(parseInt(b.dataset.cat, 10), 0);
      });
    });
    el.querySelector("#btn-prev").addEventListener("click", function () { step(-1); });
    el.querySelector("#btn-next").addEventListener("click", function () { step(1); });
    el.querySelector("#k-prev").addEventListener("click", function () { step(-1); });
    el.querySelector("#k-next").addEventListener("click", function () { step(1); });
    el.querySelector("#k-space").addEventListener("click", function () { step(1); });
    el.querySelector("#k-enter").addEventListener("click", randomItem);
    el.querySelector("#btn-power").addEventListener("click", function () { setPower(!on); });
    el.querySelector("#btn-run").addEventListener("click", function () { setPower(true); });
    el.querySelector("#btn-stop").addEventListener("click", function () { setPower(false); });

    function onKey(e) {
      if (e.ctrlKey || e.metaKey || e.altKey) return;
      var k = e.key;
      if (k >= "1" && k <= "5") {
        if (on) show(parseInt(k, 10) - 1, 0);
        e.preventDefault();
      } else if (k === "ArrowLeft") {
        step(-1);
        e.preventDefault();
      } else if (k === "ArrowRight") {
        step(1);
        e.preventDefault();
      } else if (k === " " || k === "Spacebar") {
        step(1);
        e.preventDefault();
      } else if (k === "Enter") {
        randomItem();
        e.preventDefault();
      }
    }
    document.addEventListener("keydown", onKey);

    function onResize() {
      if (!on) return;
      var c = CATS[cat];
      if (c.kind === "pixel" && img.naturalWidth) fitPixel();
      if (c.kind === "strip") {
        var it = c.items[idx];
        stopStrip();
        startStrip(it);
      }
    }
    window.addEventListener("resize", onResize);

    show(0, 0);
    boot();
    pc.classList.add("boot-pending");

    return {
      show: show,
      destroy: function () {
        document.removeEventListener("keydown", onKey);
        window.removeEventListener("resize", onResize);
        stopStrip();
      }
    };
  }

  window.PCZero = { mount: mount, cats: CATS };
})();
