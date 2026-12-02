# Presentation

`AAD_A1.pptx`: 17 slides, charts are native PowerPoint charts (editable, data inside).

Rebuild after new results (from the repository root):

```
python3 presentation/make_data.py      # results.csv, cuda_results/, git log -> presentation/data.json
node presentation/build_deck.js        # data.json -> presentation/AAD_A1.pptx  (needs: npm install pptxgenjs@3.12.0)
```

Numbers are medians of the 3 runs, as in docs/results.md; values that exist only in the docs (browser, phones,
CUDA steps, PNG CRC tables) are marked "from docs" in `make_data.py`. Speaker notes on each slide say where the data
comes from.
