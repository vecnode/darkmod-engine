(function () {
  "use strict";

  function fitScreen() {
    var screen = document.querySelector(".screen");
    if (!screen) return;
    var scale = Math.min(window.innerWidth / 1920, window.innerHeight / 1080);
    screen.style.transform = "scale(" + scale + ")";
    screen.style.left = Math.max(0, (window.innerWidth - 1920 * scale) / 2) + "px";
    screen.style.top = Math.max(0, (window.innerHeight - 1080 * scale) / 2) + "px";
  }

  window.addEventListener("resize", fitScreen);
  fitScreen();

  var rows = Array.from(document.querySelectorAll(".job-row"));
  if (!rows.length) return;

  var filters = Array.from(document.querySelectorAll(".filter"));
  var search = document.getElementById("mission-search");
  var count = document.getElementById("visible-count");
  var empty = document.getElementById("empty-state");
  var activeFilter = "all";

  function applyFilter() {
    var query = search ? search.value.trim().toLowerCase() : "";
    var visible = 0;

    rows.forEach(function (row) {
      var matchesFilter =
        activeFilter === "all" || row.dataset.state.split(" ").indexOf(activeFilter) !== -1;
      var matchesSearch = !query || row.textContent.toLowerCase().indexOf(query) !== -1;
      var show = matchesFilter && matchesSearch;
      row.hidden = !show;
      if (show) visible += 1;
    });

    if (count) count.textContent = String(visible).padStart(2, "0");
    if (empty) empty.classList.toggle("visible", visible === 0);

    var selected = rows.find(function (row) {
      return row.getAttribute("aria-pressed") === "true";
    });
    if (selected && selected.hidden) {
      var firstVisible = rows.find(function (row) {
        return !row.hidden;
      });
      if (firstVisible) selectRow(firstVisible);
    }
  }

  function selectRow(row) {
    rows.forEach(function (candidate) {
      candidate.setAttribute("aria-pressed", candidate === row ? "true" : "false");
    });

    var title = document.getElementById("feature-title");
    var description = document.getElementById("feature-description");
    var status = document.getElementById("feature-status");
    var meta = document.getElementById("feature-meta");
    var actionLabel = document.getElementById("feature-action-label");
    var art = document.getElementById("feature-art");

    if (title) title.textContent = row.dataset.title;
    if (description) description.textContent = row.dataset.description;
    if (status) {
      status.textContent = row.dataset.statusLabel;
      status.classList.toggle("available", row.dataset.state.indexOf("installed") === -1);
    }
    if (meta) meta.textContent = row.dataset.meta;
    if (actionLabel) actionLabel.textContent = row.dataset.action;
    if (art) art.style.opacity = "0.48";
    window.setTimeout(function () {
      if (art) art.style.opacity = "1";
    }, 120);
  }

  filters.forEach(function (button) {
    button.addEventListener("click", function () {
      activeFilter = button.dataset.filter;
      filters.forEach(function (candidate) {
        candidate.setAttribute("aria-pressed", candidate === button ? "true" : "false");
      });
      applyFilter();
    });
  });

  rows.forEach(function (row) {
    row.addEventListener("click", function () {
      selectRow(row);
    });
  });

  if (search) search.addEventListener("input", applyFilter);

  document.addEventListener("keydown", function (event) {
    if (event.key === "/" && search && document.activeElement !== search) {
      event.preventDefault();
      search.focus();
    }
    if (event.key === "Escape" && search && document.activeElement === search) {
      search.value = "";
      applyFilter();
      search.blur();
    }

    if (search && document.activeElement === search) return;
    if (event.key !== "ArrowDown" && event.key !== "ArrowUp") return;

    var visibleRows = rows.filter(function (row) {
      return !row.hidden;
    });
    if (!visibleRows.length) return;

    event.preventDefault();
    var selectedIndex = visibleRows.findIndex(function (row) {
      return row.getAttribute("aria-pressed") === "true";
    });
    var direction = event.key === "ArrowDown" ? 1 : -1;
    var next = visibleRows[(selectedIndex + direction + visibleRows.length) % visibleRows.length];
    selectRow(next);
    next.focus();
  });

  applyFilter();
})();
